#pragma once

#include "HardwareProbe.h"
#include "QemuLauncher.h"
#include "QmpClient.h"

#include <QElapsedTimer>
#include <QFutureWatcher>
#include <QPointer>
#include <QProcess>
#include <QTemporaryDir>
#include <QUrl>
#include <QWindow>
#include <memory>

class VmManager : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString report READ report NOTIFY changed)
    Q_PROPERTY(QString state READ state NOTIFY changed)
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool controlled READ controlled NOTIFY changed)
    Q_PROPERTY(bool venus READ venus NOTIFY changed)
    Q_PROPERTY(QWindow* display READ display NOTIFY changed)
    Q_PROPERTY(QString log READ log NOTIFY logChanged)
public:
    explicit VmManager(bool embed);
    ~VmManager() override;

    QString report() const { return detected ? host.report() : "Verificando o host…"; }
    QString state() const { return label; }
    bool available() const { return detected && host.kvm && host.qemu && host.virgl; }
    bool busy() const { return active; }
    bool controlled() const { return connected; }
    bool venus() const { return host.venus && host.vulkan; }
    QWindow *display() const { return window; }
    QString log() const { return output; }

    Q_INVOKABLE void start(const QUrl &iso, bool useVenus, int ram, int cores);
    Q_INVOKABLE void reset();
    Q_INVOKABLE void powerdown();
    Q_INVOKABLE void stop();

signals:
    void changed();
    void logChanged();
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

    HardwareProbe host;
    QFutureWatcher<HardwareProbe> probe;
    QFutureWatcher<QString> preparation;
    std::unique_ptr<QTemporaryDir> run;
    QemuLauncher vm;
    QProcess qemu;
    QmpClient qmp;
    QProcess adb;
    QTimer poll, deadline, search, forceStop;
    QElapsedTimer elapsed;
    QPointer<QWindow> window;
    QString output;
    QString label = "Aguardando";
    bool adbUsed = false;
    const bool embed;
    bool detected = false;
    bool active = false;
    bool connected = false;
    bool stopping = false;
};
