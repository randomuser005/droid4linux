#pragma once
#include "SharedFiles.h"
#include <QElapsedTimer>
#include <QProcess>
#include <QTimer>
#include <QUrl>
#include <QSize>
#include <memory>

// One adb transport per VM. Never run an unqualified command on a connected phone.
class GuestLink : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(bool missing MEMBER missing NOTIFY changed)
    Q_PROPERTY(bool monitor MEMBER monitor)
    Q_PROPERTY(int fps MEMBER fps NOTIFY stats)
    Q_PROPERTY(int hz MEMBER hz NOTIFY stats)
    Q_PROPERTY(bool portrait MEMBER portrait NOTIFY stats)
    Q_PROPERTY(int rotation MEMBER rotation NOTIFY stats)
    Q_PROPERTY(QString activePackage READ activePackage NOTIFY packageChanged)
    Q_PROPERTY(double logicalAspect READ logicalAspect NOTIFY stats)
    Q_PROPERTY(bool focused MEMBER focused)
    Q_PROPERTY(bool copying READ copying NOTIFY changed)
  public:
    GuestLink();
    ~GuestLink() override;
    void start(const QString &serial, const QString &runtime, const QVariantMap &settings, bool watchNdk);
    void stop();
    double physicalAspect() const { return physical; }
    bool available() const { return online; }
    bool copying() const { return transfer.state() != QProcess::NotRunning; }
    Q_INVOKABLE void contact(int id, double x, double y, bool down);
    Q_INVOKABLE void clear();
    Q_INVOKABLE void installApk(const QUrl &file);
    QString activePackage() const { return currentPackage; }
    double logicalAspect() const { return logical.isEmpty() ? 0 : double(logical.width()) / logical.height(); }
    Q_INVOKABLE void resizeDisplay(int width, int height);
    Q_INVOKABLE void installIntegration();
    Q_INVOKABLE void rotate(int mode);
  signals:
    void notice(const QString &text);
    void changed();
    void stats();
    void aspectChanged();
    void packageChanged();
    void unsupportedArmSyscall();

  private:
    void send(const QByteArray &command);
    void read();
    void sync();
    void check();
    void measured();
    void applySize();
    int appOrientation = 0;
    void integration(const QByteArray &status);
    void setPackage(const QString &package);
    QString currentPackage;
    QSize viewport, logical;
    bool dynamicResolution = false, sizePending = false, taskService = false;
    QTimer appTimer;
    QString serial, remote, runtimePath, displaySize;
    QVariantList folders;
    std::unique_ptr<SharedFiles> shares;
    QProcess files, probe;
    QTimer telemetry;
    QElapsedTimer fpsClock;
    int fps = -1, hz = 0, rotation = 0, rate = 0, density = 0, checks = 0, lastUid = -1;
    bool checkNdkCrash = false;
    bool missing = false, monitor = false, portrait = false, detecting = false, readyForFiles = false;
    qint64 lastFrame = -1;
    QTimer probeTimeout;
    double physical = 0;
    QProcess push, bridge, transfer, orientation;
    QTimer poll;
    bool online = false, focused = false, sharing = false, writing = false, stopped = true;
};
