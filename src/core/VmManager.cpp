#include <QCoreApplication>
#include "VmManager.h"
#include "SdlWindow.h"

#include <QDir>
#include <QGuiApplication>
#include <QStandardPaths>
#include <QTextStream>
#include <QtConcurrentRun>
#include <QBuffer>
#include <QImage>
#include <cmath>

VmManager::VmManager()
{
    connect(&probe, &QFutureWatcherBase::finished, this, [this] {
        host = probe.result();
        detected = true;
        label = available() ? QCoreApplication::translate("Emulator", "Ready") : QCoreApplication::translate("Emulator", "Unsupported computer");
        if (!available())
            append(QCoreApplication::translate("Emulator", "Check access to /dev/kvm, QEMU 9.2 or newer, SDL and virtio-gpu-gl-pci."));
        emit changed();
        emit probed();
        if (!pending.isEmpty()) {
            auto settings = pending;
            pending.clear();
            start(settings);
        }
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
            append(QCoreApplication::translate("Emulator", "Install adb to check Android status."));
    });
    connect(&qemu, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        append(qemu.errorString());
        if (error == QProcess::FailedToStart)
            finish();
    });
    connect(&qemu, &QProcess::finished, this, [this](int code) {
        append(QCoreApplication::translate("Emulator", "QEMU exited with code %1.").arg(code));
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
        if (event == "STOP" || event == "RESUME") {
            frozen = event == "STOP";
            emit changed();
        }
        if (event == "RESET" && !stopping) {
            android = false;
            frame.clear();
            emit previewChanged();
            label = QCoreApplication::translate("Emulator", "Restarting");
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
    inputTimeout.setSingleShot(true);
    cameraTimeout.setSingleShot(true);
    connect(&inputTimeout, &QTimer::timeout, &input, &QProcess::kill);
    connect(&cameraTimeout, &QTimer::timeout, &camera, &QProcess::kill);
    connect(&input, &QProcess::finished, this, [this](int code) {
        inputTimeout.stop();
        if (code && !stopping)
            emit notice(QCoreApplication::translate("Emulator", "Android did not receive the command."));
        dispatch();
    });
    connect(&camera, &QProcess::finished, this, [this](int code) {
        cameraTimeout.stop();
        const auto bytes = camera.readAllStandardOutput();
        if (stopping || !android)
            return;
        auto image = QImage::fromData(bytes, "PNG");
        if (code || image.isNull()) {
            if (saving)
                emit notice(QCoreApplication::translate("Emulator", "Could not take a screenshot."));
            return;
        }
        screenSize = image.size();
        if (saving) {
            QDir dir(QStandardPaths::writableLocation(QStandardPaths::PicturesLocation));
            const auto path = dir.filePath("droid4linux-" + QDateTime::currentDateTime().toString("yyyyMMdd-hhmmsszzz") + ".png");
            if (dir.mkpath(".") && image.save(path))
                emit notice(QCoreApplication::translate("Emulator", "Screenshot saved to ") + path);
            else
                emit notice(QCoreApplication::translate("Emulator", "Could not save the screenshot."));
        }
        QByteArray compressed;
        QBuffer buffer(&compressed);
        buffer.open(QIODevice::WriteOnly);
        image.scaledToWidth(960, Qt::SmoothTransformation).save(&buffer, "PNG");
        frame = "data:image/png;base64," + QString::fromLatin1(compressed.toBase64());
        emit previewChanged();
    });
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

void VmManager::start(const QVariantMap &settings)
{
    if (!detected) {
        pending = settings;
        return;
    }
    const bool useVenus = settings.value("venus").toBool();
    const auto iso = QUrl::fromLocalFile(settings.value("iso").toString());
    const int ram = settings.value("memory").toInt() * 1024;
    const int cores = settings.value("cores").toInt();
    embed = !settings.value("separate").toBool() && qGuiApp->platformName() == "xcb";
    if (active)
        return;
    if (!available() || (useVenus && !venus()) || (!iso.isLocalFile() && settings.value("diskDir").toString().isEmpty())) {
        append(QCoreApplication::translate("Emulator", "Check the system requirements, graphics settings and ISO."));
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
    vm = {iso.toLocalFile(), run->path(), useVenus, ram, cores,
          settings.value("resolution", "1280x720").toString(), settings.value("internet", true).toBool(), settings.value("diskDir").toString()};
    startTime = QDateTime::currentMSecsSinceEpoch();
    active = true;
    stopping = false;
    label = vm.diskDir.isEmpty() ? QCoreApplication::translate("Emulator", "Reading ISO")
                                 : QCoreApplication::translate("Emulator", "Starting");
    output.clear();
    append((vm.diskDir.isEmpty() ? QCoreApplication::translate("Emulator", "Temporary session · ") : QCoreApplication::translate("Emulator", "Installed Android · ")) + QString(useVenus ? "Venus" : "VirGL"));
    emit changed();
    preparation.setFuture(QtConcurrent::run([config = vm] { return config.prepare(); }));
}

void VmManager::launch()
{
    label = QCoreApplication::translate("Emulator", "Starting");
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
        append(QCoreApplication::translate("Emulator", "Could not embed the display. Using a separate SDL window."));
        return;
    }
    window = findSdlWindow(qemu.processId());
    if (window) {
        search.stop();
        append(QCoreApplication::translate("Emulator", "Found the SDL window for the QEMU process."));
        emit changed();
    }
}

void VmManager::startAdb()
{
    if (elapsed.elapsed() < 7000 || adb.state() != QProcess::NotRunning)
        return;
    if (elapsed.elapsed() > 90000) {
        poll.stop();
        label = QCoreApplication::translate("Emulator", "Android has not responded");
        append(QCoreApplication::translate("Emulator", "Check the display and ADB connection. QEMU is still running."));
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
            "cmd gpu vkjson | grep -m1 deviceName || echo 'Vulkan: N/A'"});
        deadline.start(6000);
        return;
    }
    if (!result.contains("GLES:"))
        return;
    poll.stop();
    android = true;
    capture();
    label = QCoreApplication::translate("Emulator", "Running");
    append(QCoreApplication::translate("Emulator", "Boot confirmed by ADB in %1 s").arg(elapsed.elapsed() / 1000.0, 0, 'f', 1));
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
    if (android && !frozen && !stopping)
        enqueue({"keyevent", "--longpress", "26"});
    else if (connected)
        qmp.execute("system_powerdown");
}

void VmManager::stop()
{
    pending.clear();
    if (!active || stopping)
        return;
    stopping = true;
    poll.stop();
    search.stop();
    label = QCoreApplication::translate("Emulator", "Stopping");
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
    controller.release();
    qmp.close();
    android = frozen = false;
    inputs.clear();
    for (auto *p : {&input, &camera}) {
        if (p->state() != QProcess::NotRunning) {
            p->kill();
            p->waitForFinished(1000);
        }
    }
    frame.clear();
    screenSize = {};
    emit previewChanged();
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
    label = QCoreApplication::translate("Emulator", "Stopped");
    emit changed();
    emit stopped();
}

void VmManager::pause()
{
    controller.release();
    if (connected)
        qmp.execute(frozen ? "cont" : "stop");
}

void VmManager::capture(bool save)
{
    if (!android || frozen || stopping)
        return;
    if (camera.state() != QProcess::NotRunning) {
        saving |= save;
        return;
    }
    saving = save;
    camera.start("adb", {"-s", vm.adbSerial(), "exec-out", "screencap", "-p"});
    cameraTimeout.start(6000);
}

void VmManager::enqueue(const QStringList &args)
{
    if (android && !frozen && !stopping && inputs.size() < 12) {
        inputs.enqueue(args);
        dispatch();
    }
}

void VmManager::dispatch()
{
    if (inputs.isEmpty() || input.state() != QProcess::NotRunning || stopping)
        return;
    input.start("adb", QStringList{"-s", vm.adbSerial(), "shell", "input"} + inputs.dequeue());
    inputTimeout.start(3000);
}

void VmManager::sendKey(int code)
{
    enqueue({"keyevent", QString::number(code)});
}

void VmManager::tap(double x, double y)
{
    if (!screenSize.isValid() || !std::isfinite(x) || !std::isfinite(y))
        return;
    enqueue({"tap", QString::number(qRound(qBound(0., x, 1.) * (screenSize.width() - 1))),
            QString::number(qRound(qBound(0., y, 1.) * (screenSize.height() - 1)))});
}
