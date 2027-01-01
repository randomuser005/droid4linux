#pragma once

#include <QCoreApplication>
#include "HardwareProbe.h"
#include "QemuLauncher.h"
#include "PlayerInput.h"
#include "GuestLink.h"

#include <QElapsedTimer>
#include <QFutureWatcher>
#include <QPointer>
#include <QProcess>
#include <QTemporaryDir>
#include <QUrl>
#include <QWindow>
#include <QQueue>
#include <QDateTime>
#include <memory>

class VmManager : public QObject {
    Q_OBJECT
    Q_PROPERTY(GuestLink* link READ link CONSTANT)
    Q_PROPERTY(PlayerInput* controls READ controls CONSTANT)
    Q_PROPERTY(QString report READ report NOTIFY changed)
    Q_PROPERTY(QString state READ state NOTIFY changed)
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool controlled READ controlled NOTIFY changed)
    Q_PROPERTY(bool venus READ venus NOTIFY changed)
    Q_PROPERTY(QWindow* display READ display NOTIFY changed)
    Q_PROPERTY(bool failed MEMBER failed NOTIFY changed)
    Q_PROPERTY(bool paused READ paused NOTIFY changed)
    Q_PROPERTY(bool ready READ ready NOTIFY changed)
    Q_PROPERTY(qint64 started READ started NOTIFY changed)
    Q_PROPERTY(QString preview READ preview NOTIFY previewChanged)
    Q_PROPERTY(QString log READ log NOTIFY logChanged)
public:
    VmManager();
    ~VmManager() override;

    QString report() const { return detected ? host.report() : QCoreApplication::translate("Emulator", "Checking your computer…"); }
    QString state() const { return label; }
    bool available() const { return detected && host.kvm && host.qemu; }
    bool busy() const { return active; }
    bool controlled() const { return connected; }
    bool venus() const { return host.venus && host.vulkan; }
    QWindow *display() const { return window; }
    QString log() const { return output; }

    bool paused() const { return frozen; }
    bool ready() const { return android; }
    qint64 started() const { return startTime; }
    QString preview() const { return frame; }
    Q_INVOKABLE void start(const QVariantMap &settings);
    GuestLink *link() { return &guest; }
    PlayerInput *controls() { return &controller; }
    Q_INVOKABLE void pause();
    Q_INVOKABLE void setPlayerVisible(bool visible);
    Q_INVOKABLE void capture(bool save = false);
    Q_INVOKABLE void sendKey(int code);
    Q_INVOKABLE void tap(double x, double y);
    Q_INVOKABLE void reset();
    Q_INVOKABLE void powerdown();
    Q_INVOKABLE void stop();

signals:
    void changed();
    void logChanged();
    void previewChanged();
    void notice(const QString &message);
    void probed();
    void booted(bool accelerated, qint64 milliseconds);
    void stopped();

private:
    void append(const QString &line);
    void launch();
    void finish();
    void startAdb();
    void checkGuest();
    void attach();
    void enqueue(const QStringList &args);
    void dispatch();

    HardwareProbe host;
    QFutureWatcher<HardwareProbe> probe;
    QFutureWatcher<QString> preparation;
    std::unique_ptr<QTemporaryDir> run;
    QemuLauncher vm;
    QProcess qemu;
    QmpClient qmp;
    PlayerInput controller{qmp};
    QProcess adb;
    QTimer poll, deadline, search, forceStop;
    QElapsedTimer elapsed;
    QPointer<QWindow> window;
    QString output;
    QString label = QCoreApplication::translate("Emulator", "Waiting");
    bool adbUsed = false;
    GuestLink guest;
    bool hiddenPaused = false, playerHidden = false;
    bool frozen = false;
    bool android = false;
    qint64 startTime = 0;
    QString frame;
    QSize screenSize;
    QProcess input, camera;
    QTimer inputTimeout, cameraTimeout;
    QQueue<QStringList> inputs;
    bool saving = false;
    QVariantMap pending;
    bool detected = false;
    bool active = false;
    bool connected = false;
    bool stopping = false, failed = false;
};
