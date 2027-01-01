#include "GuestLink.h"
#include "FrameMeter.h"
#include <QClipboard>
#include <QCryptographicHash>
#include "GuestDisplay.h"
#include <QFileInfo>
#include <QFile>
#include <QGuiApplication>
#include <QRegularExpression>
#include <QUuid>
#include <QtEndian>
#include <cmath>

namespace
{
QString msg(const char *text)
{
    return QCoreApplication::translate("Emulator", text);
}
} // namespace

GuestLink::GuestLink()
{
    connect(&push, &QProcess::finished, this, [this](int code) {
        if (stopped)
            return;
        if (code) {
            emit notice(msg("Could not start Android touch controls."));
            return;
        }
        bridge.start("adb", {"-s", serial, "shell", "-T",
                             "chmod 444 " + remote + " && CLASSPATH=" + remote +
                                 " app_process / TouchBridge; rm -f " + remote});
    });
    connect(&bridge, &QProcess::readyReadStandardOutput, this, &GuestLink::read);
    connect(&bridge, &QProcess::finished, this, [this] {
        online = taskService = false;
        appTimer.stop();
        setPackage({});
        poll.stop();
        emit changed();
        if (!stopped)
            emit notice(msg("Android touch service unavailable. Using the virtual mouse."));
    });
    // Schedule the next query after a reply so a paused VM cannot build up requests.
    appTimer.setSingleShot(true);
    connect(&appTimer, &QTimer::timeout, this, [this] { send("app"); });
    connect(&poll, &QTimer::timeout, this, [this] {
        if (focused)
            send("get");
    });
    connect(QGuiApplication::clipboard(), &QClipboard::dataChanged, this, &GuestLink::sync);
    connect(&transfer, &QProcess::stateChanged, this, &GuestLink::changed);
    connect(&transfer, &QProcess::finished, this, [this](int code) {
        if (stopped)
            return;
        auto response = QString::fromUtf8(transfer.readAllStandardError() + transfer.readAllStandardOutput());
        checks = 0;
        if (code || response.contains("Failure ["))
            emit notice(msg("Transfer failed.") + " " + response.trimmed().right(160));
        else
            emit notice(msg("APK installed."));
    });
    connect(&files, &QProcess::readyReadStandardOutput, this, [this] {
        while (files.canReadLine() && shares) {
            auto response = shares->reply(files.readLine());
            qint32 size = qToBigEndian<qint32>(response.isNull() ? -1 : response.size());
            files.write(reinterpret_cast<char *>(&size), sizeof(size));
            if (!response.isEmpty())
                files.write(response);
        }
    });
    connect(&files, &QProcess::finished, this, [this] { lastUid = -1; });
    probeTimeout.setSingleShot(true);
    connect(&probeTimeout, &QTimer::timeout, &probe, &QProcess::kill);
    connect(&telemetry, &QTimer::timeout, this, &GuestLink::check);
    connect(&probe, &QProcess::finished, this, &GuestLink::measured);
    connect(&orientation, &QProcess::finished, this, [this](int code) {
        if (stopped)
            return;
        if (sizePending)
            applySize();
        if (code)
            emit notice(msg("This Android image cannot change orientation."));
    });
}
GuestLink::~GuestLink()
{
    stop();
}

void GuestLink::start(const QString &target, const QString &runtime, const QVariantMap &settings, bool watchNdk)
{
    stop();
    checkNdkCrash = watchNdk;
    serial = target;
    stopped = false;
    sharing = settings.value("clipboard").toBool();
    runtimePath = runtime;
    folders = settings.value("folders").toList();
    displaySize = settings.value("resolution", "1280x720").toString();
    dynamicResolution = settings.value("dynamicResolution").toBool();
    density = settings.value("density").toInt();
    if (density < 120 || density > 640)
        density = 0;
    rate = settings.value("refresh").toInt();
    if (!QList<int>{30, 60, 75, 90, 120, 144, 165, 240}.contains(rate))
        rate = 0;
    rotation = appOrientation = 0;
    physical = 0;
    emit aspectChanged();
    portrait = displaySize.section('x', 0, 0).toInt() < displaySize.section('x', 1).toInt();
    fps = -1;
    hz = 0;
    lastFrame = -1;
    fpsClock.invalidate();
    checks = 0;
    missing = false;
    emit stats();
    const auto path = runtime + "/bridge.dex";
    const auto name = QUuid::createUuid().toString(QUuid::Id128);
    remote = "/data/local/tmp/d4l-" + name + ".dex";
    if (!QFileInfo::exists(path) && !QFile::copy(":/guest/TouchBridge.dex", path)) {
        emit notice(msg("Could not start Android touch controls."));
        return;
    }
    telemetry.start(1050);
    rotate(0);
    check();
    push.start("adb", {"-s", serial, "push", path, remote});
}

void GuestLink::stop()
{
    stopped = true;
    poll.stop();
    telemetry.stop();
    probeTimeout.stop();
    appTimer.stop();
    taskService = sizePending = false;
    setPackage({});
    logical = viewport = {};
    shares.reset();
    readyForFiles = missing = false;
    lastUid = -1;
    if (online) {
        clear();
        bridge.closeWriteChannel();
        bridge.waitForFinished(300);
    }
    online = false;
    for (auto proc : {&push, &bridge, &transfer, &orientation, &files, &probe}) {
        if (proc->state() != QProcess::NotRunning) {
            proc->kill();
            proc->waitForFinished(500);
        }
    }
    serial.clear();
    emit changed();
}

void GuestLink::send(const QByteArray &line)
{
    if (online && bridge.state() == QProcess::Running)
        bridge.write(line + "\n");
}

void GuestLink::contact(int id, double x, double y, bool down)
{
    if (!std::isfinite(x) || !std::isfinite(y))
        return;
    send(QByteArray(down ? "move " : "up ") + QByteArray::number(id) + " " +
         QByteArray::number(qBound(0., x, 1.)) + " " + QByteArray::number(qBound(0., y, 1.)));
}

void GuestLink::clear()
{
    send("clear");
}

void GuestLink::sync()
{
    if (!online || !sharing || !focused || writing)
        return;
    const auto text = QGuiApplication::clipboard()->text();
    if (!text.isEmpty() && text.size() <= 16384)
        send("set " + text.toUtf8().toBase64());
}

void GuestLink::read()
{
    while (bridge.canReadLine()) {
        auto line = bridge.readLine().trimmed();
        if (line == "ready") {
            online = true;
            readyForFiles = true;
            checks = 0;
            emit changed();
            send("app");
            if (sharing)
                poll.start(1200);
        } else if (line.startsWith("app ")) {
            taskService = true;
            appTimer.start(200);
            setPackage(QString::fromUtf8(line.mid(4)));
        } else if (line.startsWith("error app")) {
            appTimer.stop();
            taskService = false;
            setPackage({});
        } else if (line.startsWith("clip ") && line.size() < 90000 && sharing && focused) {
            writing = true;
            QGuiApplication::clipboard()->setText(QString::fromUtf8(QByteArray::fromBase64(line.mid(5))));
            writing = false;
        } else if (line.startsWith("error get") || line.startsWith("error set")) {
            if (sharing)
                emit notice(msg("Clipboard access is unavailable on this image."));
            sharing = false;
            poll.stop();
        } else if (line.startsWith("error move")) {
            bridge.terminate();
        }
    }
}

void GuestLink::installApk(const QUrl &file)
{
    const QFileInfo apk(file.toLocalFile());
    if (stopped || copying() || !file.isLocalFile() || !apk.isFile() || !apk.isReadable() ||
        apk.suffix().compare("apk", Qt::CaseInsensitive))
        return;
    emit notice(msg("Installing APK…"));
    transfer.start("adb", {"-s", serial, "install", "-r", apk.absoluteFilePath()});
}

void GuestLink::setPackage(const QString &package)
{
    const QString name = GuestDisplay::validPackage(package) ? package : QString();
    if (currentPackage != name) {
        currentPackage = name;
        emit packageChanged();
    }
}

void GuestLink::installIntegration()
{
    if (!missing || stopped || copying())
        return;
    const auto path = runtimePath + "/droid4linux-integration.apk";
    if (!QFileInfo::exists(path) && !QFile::copy(":/guest/droid4linux-integration.apk", path)) {
        emit notice(msg("Transfer failed."));
        return;
    }
    installApk(QUrl::fromLocalFile(path));
}

void GuestLink::check()
{
    if (stopped || probe.state() != QProcess::NotRunning)
        return;
    detecting = checks++ % 8 == 0;
    QString command = "dumpsys activity activities | grep -E "
                      "'requestedOrientation=|topResumedActivity|mResumedActivity|ResumedActivity|mFocusedApp'"
                      " | head -20; wm size; ";
    if (monitor)
        command += "dumpsys SurfaceFlinger --hwc | grep 'Total frames count:' | head -1; ";
    if (monitor || !hz)
        command += "echo LATENCY; dumpsys SurfaceFlinger --latency | sed -n '1p'; ";
    if (detecting) {
        // Send only a fixed marker over ADB. Keep crash details in Android.
        if (checkNdkCrash)
            command += "logcat -b crash -t 256 -s DEBUG:F 2>/dev/null | "
                       "grep -Fq \"Abort message: 'Unsupported guest syscall number in PR_SET_SECCOMP'\" "
                       "&& echo D4L_NDK_SECCOMP; ";
        command += "echo PACKAGE; pm list packages -U --user 0 io.github.randomuser005.droid4linux.integration "
                   "&& echo OK; ";
        if (!folders.isEmpty())
            command += "apk=$(pm path --user 0 io.github.randomuser005.droid4linux.integration | head -1 | cut "
                       "-d: -f2); if [ -n \"$apk\" ]; then sha256sum \"$apk\"; fi";
    }
    probeTimeout.start(5500);
    probe.start("adb", {"-s", serial, "shell", command});
}

void GuestLink::integration(const QByteArray &status)
{
    if (!status.split('\n').contains("OK"))
        return;
    static const QRegularExpression pattern(
        R"(package:io\.github\.randomuser005\.droid4linux\.integration\s+uid:(\d+))");
    auto uid = pattern.match(QString::fromUtf8(status)).captured(1).toInt();
    if (missing != (uid == 0)) {
        missing = uid == 0;
        emit changed();
    }
    if (!readyForFiles || folders.isEmpty())
        return;
    QFile apk(":/guest/droid4linux-integration.apk");
    bool verified =
        uid >= 10000 && apk.open(QIODevice::ReadOnly) &&
        status.contains(QCryptographicHash::hash(apk.readAll(), QCryptographicHash::Sha256).toHex() + " ");
    if (uid == lastUid && verified && files.state() == QProcess::Running)
        return;
    if (files.state() != QProcess::NotRunning) {
        files.kill();
        files.waitForFinished(500);
    }
    shares.reset();
    if (uid < 10000)
        return;
    if (!verified) {
        emit notice(msg("Shared folders require the bundled Integration APK."));
        return;
    }
    lastUid = uid;
    shares = std::make_unique<SharedFiles>(folders);
    files.start("adb", {"-s", serial, "shell", "-T",
                        "CLASSPATH=" + remote + " app_process / FileBridge " + QString::number(uid)});
}

void GuestLink::measured()
{
    probeTimeout.stop();
    auto output = probe.readAllStandardOutput();
    if (stopped)
        return;
    if (!taskService)
        setPackage(GuestDisplay::resumedPackage(output));
    if (detecting && checkNdkCrash && output.contains("\nD4L_NDK_SECCOMP\n")) {
        checkNdkCrash = false;
        emit unsupportedArmSyscall();
    }
    if (detecting && output.contains("PACKAGE") && probe.exitStatus() == QProcess::NormalExit &&
        !probe.exitCode())
        integration(output.mid(output.indexOf("PACKAGE") + 7));
    static const QRegularExpression dimensions(R"(Physical size: (\d+)x(\d+))");
    auto size = dimensions.match(QString::fromUtf8(output));
    if (size.hasMatch() && size.captured(2).toDouble() > 0) {
        double ratio = size.captured(1).toDouble() / size.captured(2).toDouble();
        if (ratio != physical) {
            physical = ratio;
            emit aspectChanged();
        }
    }
    for (const auto &line : output.split('\n')) {
        if (!line.contains("requestedOrientation="))
            continue;
        const int request = line.contains("PORTRAIT") ? 1 : line.contains("LANDSCAPE") ? 2 : 0;
        if (request != appOrientation) {
            appOrientation = request;
            if (!rotation)
                applySize();
        }
        break;
    }
    const auto pos = output.indexOf("LATENCY\n");
    if (pos >= 0) {
        const auto period = output.mid(pos + 8).split('\n').value(0).toLongLong();
        if (period > 0)
            hz = qRound(1e9 / double(period));
    }
    // A global --latency query can return only empty buffers on Android 13.
    // Use the first (since boot) DRM hardware composer counter. The second
    // counter in the same dump is reset on each query.
    const auto count = FrameMeter::total(output);
    fps = monitor && fpsClock.isValid() ? FrameMeter::rate(lastFrame, count, fpsClock.elapsed()) : -1;
    lastFrame = monitor ? count : -1;
    fpsClock.start();
    emit stats();
}

void GuestLink::resizeDisplay(int width, int height)
{
    if (stopped || !dynamicResolution || width < 1 || height < 1)
        return;
    viewport = QSize(width, height);
    applySize();
}

void GuestLink::applySize()
{
    if (stopped)
        return;
    if (orientation.state() != QProcess::NotRunning) {
        sizePending = true;
        return;
    }
    sizePending = false;
    const QSize base(displaySize.section('x', 0, 0).toInt(), displaySize.section('x', 1).toInt());
    const auto target = GuestDisplay::fit(viewport.isEmpty() ? base : viewport,
                                          rotation ? rotation : appOrientation);
    portrait = target.width() < target.height();
    if (target == logical) {
        emit stats();
        return;
    }
    const bool first = logical.isEmpty();
    logical = target;
    const int x = target.width(), y = target.height();
    emit stats();
    QString command = "wm fixed-to-user-rotation enabled; wm user-rotation lock 0; wm size " +
                      QString::number(x) + "x" + QString::number(y);
    if (first) {
        if (density)
            command +=
                "; wm density " + QString::number(density) + "; settings put system droid4linux_density 1";
        else
            command += "; if [ \"$(settings get system droid4linux_density)\" = 1 ]; then wm density reset; "
                       "settings delete system droid4linux_density; fi";
        if (rate)
            command += "; settings put system peak_refresh_rate " + QString::number(rate) +
                       "; settings put system min_refresh_rate " + QString::number(rate) +
                       "; settings put system droid4linux_rate 1";
        else
            command += "; if [ \"$(settings get system droid4linux_rate)\" = 1 ]; then settings delete system "
                       "peak_refresh_rate; settings delete system min_refresh_rate; settings delete system "
                       "droid4linux_rate; fi";
    }
    orientation.start("adb", {"-s", serial, "shell", command});
}

void GuestLink::rotate(int mode)
{
    if (mode < 0 || mode > 2)
        return;
    rotation = mode;
    applySize();
}
