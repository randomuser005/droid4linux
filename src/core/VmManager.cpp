#include "VmManager.h"
#include "SdlWindow.h"

#include <QDir>
#include <QGuiApplication>
#include <QStandardPaths>
#include <QTextStream>
#include <QtConcurrentRun>

VmManager::VmManager(bool requested) : embed(requested && qGuiApp->platformName() == "xcb")
{
    connect(&probe, &QFutureWatcherBase::finished, this, [this] {
        host = probe.result();
        detected = true;
        label = available() ? "Pronto" : "Host incompatível";
        if (!available())
            append("Verifique o acesso a /dev/kvm, QEMU ≥ 9.2, SDL e virtio-gpu-gl-pci.");
        emit changed();
        emit probed();
    });
    connect(&preparation, &QFutureWatcherBase::finished, this, [this] {
        const auto error = preparation.result();
        if (!error.isEmpty())
            append(error);
        if (stopping || !error.isEmpty())
            finish();
        else
            launch();
    });

    qemu.setProcessChannelMode(QProcess::MergedChannels);
    connect(&qemu, &QProcess::readyReadStandardOutput, this, [this] {
        append(QString::fromUtf8(qemu.readAllStandardOutput()).trimmed());
    });
    connect(&qemu, &QProcess::started, this, [this] {
        qmp.open(vm.qmpPath());
        if (embed)
            search.start(250);
        if (host.adb)
            poll.start(1500);
        else
            append("Instale o adb para consultar o Android.");
    });
    connect(&qemu, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        append(qemu.errorString());
        if (error == QProcess::FailedToStart)
            finish();
    });
    connect(&qemu, &QProcess::finished, this, [this](int code) {
        append(QString("QEMU encerrado com código %1.").arg(code));
        finish();
    });
    connect(&qmp, &QmpClient::ready, this, [this] {
        connected = true;
        emit changed();
    });
    connect(&qmp, &QmpClient::commandError, this, &VmManager::append);
    connect(&qmp, &QmpClient::failed, this, [this](const QString &error) {
        connected = false;
        if (!stopping)
            append(error);
        emit changed();
    });
    connect(&qmp, &QmpClient::status, this, [this](const QString &status) {
        append("QMP · " + status);
    });
    connect(&qmp, &QmpClient::event, this, [this](const QString &event) {
        append("QMP · " + event);
        if (event == "RESET" && !stopping) {
            label = "Reiniciando";
            elapsed.restart();
            if (host.adb)
                poll.start(1500);
            emit changed();
        }
    });
    connect(&search, &QTimer::timeout, this, &VmManager::attach);
    forceStop.setSingleShot(true);
    connect(&forceStop, &QTimer::timeout, &qemu, &QProcess::kill);

    adb.setProcessChannelMode(QProcess::MergedChannels);
    deadline.setSingleShot(true);
    connect(&deadline, &QTimer::timeout, &adb, &QProcess::kill);
    connect(&poll, &QTimer::timeout, this, &VmManager::startAdb);
    connect(&adb, &QProcess::finished, this, &VmManager::checkGuest);
    probe.setFuture(QtConcurrent::run(&HardwareProbe::detect));
}

VmManager::~VmManager()
{
    preparation.waitForFinished();
    if (qemu.state() != QProcess::NotRunning) {
        stop();
        if (!qemu.waitForFinished(1500)) {
            qemu.kill();
            qemu.waitForFinished();
        }
    }
}

void VmManager::append(const QString &line)
{
    if (line.isEmpty())
        return;
    QTextStream(stdout) << line << Qt::endl;
    output = (output + line + '\n').right(16384);
    emit logChanged();
}

void VmManager::start(const QUrl &iso, bool useVenus, int ram, int cores)
{
    if (active)
        return;
    if (!available() || (useVenus && !venus()) || !iso.isLocalFile()) {
        append("Confira os requisitos do host, o backend selecionado e a ISO.");
        emit stopped();
        return;
    }
    const auto runtime = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    const QDir base(runtime.isEmpty() ? QDir::tempPath() : runtime);
    run = std::make_unique<QTemporaryDir>(base.filePath("droid4linux.XXXXXX"));
    if (!run->isValid()) {
        append(run->errorString());
        emit stopped();
        return;
    }
    vm = {iso.toLocalFile(), run->path(), useVenus, ram, cores};
    active = true;
    stopping = false;
    label = "Lendo ISO";
    output.clear();
    append("Modo Live · " + QString(useVenus ? "Venus" : "VirGL") + " · " + vm.image);
    emit changed();
    preparation.setFuture(QtConcurrent::run([config = vm] { return config.prepare(); }));
}

void VmManager::launch()
{
    label = "Iniciando";
    emit changed();
    auto env = QProcessEnvironment::systemEnvironment();
    if (embed) {
        env.insert("SDL_VIDEODRIVER", "x11");
        env.insert("SDL_VIDEO_DRIVER", "x11");
    }
    qemu.setProcessEnvironment(env);
    append("ADB · " + vm.adbSerial());
    elapsed.start();
    qemu.start("qemu-system-x86_64", vm.arguments());
}

void VmManager::attach()
{
    if (elapsed.elapsed() > 10000) {
        search.stop();
        append("Janela SDL separada. Não foi possível incorporá-la.");
        return;
    }
    window = findSdlWindow(qemu.processId());
    if (window) {
        search.stop();
        append("Janela SDL encontrada pelo PID do QEMU.");
        emit changed();
    }
}

void VmManager::startAdb()
{
    if (elapsed.elapsed() < 7000 || adb.state() != QProcess::NotRunning)
        return;
    if (elapsed.elapsed() > 90000) {
        poll.stop();
        label = "Sem confirmação do Android";
        append("Confira a tela e a conexão ADB. O QEMU continua ativo.");
        emit changed();
        return;
    }
    adbUsed = true;
    adb.start("adb", {"connect", vm.adbSerial()});
    deadline.start(6000);
}

void VmManager::checkGuest()
{
    deadline.stop();
    const auto result = QString::fromUtf8(adb.readAllStandardOutput()).trimmed();
    if (stopping || !poll.isActive() || adb.exitCode() != 0)
        return;
    if (adb.arguments().first() == "connect") {
        // Scope every shell command to this VM, even with USB phones attached.
        adb.start("adb", {"-s", vm.adbSerial(), "shell",
            "test \"$(getprop sys.boot_completed)\" = 1 || exit 1; "
            "echo Android $(getprop ro.build.version.release); "
            "echo ABI $(getprop ro.product.cpu.abilist); "
            "dumpsys SurfaceFlinger | grep '^GLES:' || exit 1; "
            // The initial Bliss chooser can be blank with VirGL. Only select
            // Launcher3 in this disposable Live session when the chooser is active.
            "if dumpsys window | grep mCurrentFocus | grep -q ResolverActivity; then "
            "cmd package set-home-activity --user 0 com.android.launcher3/.uioverrides.QuickstepLauncher "
            ">/dev/null 2>&1 && am start -a android.intent.action.MAIN -c android.intent.category.HOME "
            "-p com.android.launcher3; fi; "
            "cmd gpu vkjson | grep -m1 deviceName || echo 'Vulkan sem dispositivo confirmado'"});
        deadline.start(6000);
        return;
    }
    if (!result.contains("GLES:"))
        return;
    poll.stop();
    label = "Android ativo";
    append(QString("Boot confirmado por ADB em %1 s").arg(elapsed.elapsed() / 1000.0, 0, 'f', 1));
    append(result);
    emit changed();
    const bool vulkan = result.contains("deviceName")
        && !result.contains("llvmpipe", Qt::CaseInsensitive)
        && !result.contains("SwiftShader", Qt::CaseInsensitive);
    emit booted(result.contains("virgl", Qt::CaseInsensitive) && (!vm.venus || vulkan),
                elapsed.elapsed());
}

void VmManager::reset()
{
    if (connected)
        qmp.execute("system_reset");
}

void VmManager::powerdown()
{
    if (connected) {
        append("Solicitação ACPI enviada. Confirme o desligamento no Android, se necessário.");
        qmp.execute("system_powerdown");
    }
}

void VmManager::stop()
{
    if (!active || stopping)
        return;
    stopping = true;
    poll.stop();
    search.stop();
    label = "Encerrando";
    emit changed();
    if (qemu.state() != QProcess::NotRunning) {
        if (connected)
            qmp.execute("quit");
        else
            qemu.terminate();
        forceStop.start(3000);
    }
}

void VmManager::finish()
{
    stopping = true;
    poll.stop();
    search.stop();
    forceStop.stop();
    deadline.stop();
    qmp.close();
    if (adb.state() != QProcess::NotRunning) {
        adb.kill();
        adb.waitForFinished(1000);
    }
    if (adbUsed) {
        adbUsed = false;
        adb.start("adb", {"disconnect", vm.adbSerial()});
        if (!adb.waitForFinished(1000)) {
            adb.kill();
            adb.waitForFinished(500);
        }
    }
    if (window)
        window->deleteLater();
    window = nullptr;
    run.reset();
    active = connected = false;
    label = "Parado";
    emit changed();
    emit stopped();
}
