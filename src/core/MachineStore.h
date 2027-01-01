#pragma once
#include <QObject>
#include "Host.h"
#include <QProcess>
#include <QFutureWatcher>
#include <QUrl>
#include <QVariantList>

class MachineStore : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool downloading READ downloading NOTIFY downloadChanged)
    Q_PROPERTY(QString downloadText READ downloadText NOTIFY downloadChanged)
    Q_PROPERTY(int maxCores READ maxCores CONSTANT)
    Q_PROPERTY(int maxMemory READ maxMemory CONSTANT)
    Q_PROPERTY(QStringList resolutions READ resolutions CONSTANT)
    Q_PROPERTY(QVariantList machines READ machines NOTIFY changed)
    Q_PROPERTY(QString defaultId READ defaultId NOTIFY changed)
    Q_PROPERTY(QString installedEdition READ installedEdition CONSTANT)
    Q_PROPERTY(QString installedImage READ installedImage CONSTANT)
    Q_PROPERTY(QString installing READ installing NOTIFY progressChanged)
    Q_PROPERTY(QString progress READ progress NOTIFY progressChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
public:
    bool downloading() const { return fetch.state()!=QProcess::NotRunning; }
    QString downloadText() const { return transfer; }
    Q_INVOKABLE void download(const QString &edition);
    Q_INVOKABLE void cancelDownload() { fetch.terminate(); }
    int maxCores() const { return Host::cores(); }
    int maxMemory() const { return Host::memory(); }
    QStringList resolutions() const { return Host::resolutions; }
    Q_INVOKABLE QVariantList devices(const QString &type) const { return Host::devices(type); }
    Q_INVOKABLE void grantUsb(const QString &id);
    Q_INVOKABLE bool floating(const QString &id, bool value);
    Q_INVOKABLE bool bindControl(const QString &id, const QVariantMap &binding);
    explicit MachineStore(const QString &directory);
    ~MachineStore() override {
        if (downloading()) {
            cancelDownload();
            fetch.waitForFinished(2000);
        }
        job.waitForFinished();
    }
    QString installing() const { return target; }
    QString progress() const { return stage; }
    Q_INVOKABLE void expandDisk(const QString &id, int gib);
    Q_INVOKABLE void install(const QString &id, int gib);
    QVariantList machines() const { return rows; }
    QString defaultId() const { return primary; }
    QString installedEdition() const { return systemEdition; }
    QString installedImage() const { return systemImage; }
    QString error() const { return lastError; }
    Q_INVOKABLE QVariantMap find(const QString &id) const;
    Q_INVOKABLE QString save(const QString &id, const QVariantMap &values);
    Q_INVOKABLE bool setDefault(const QString &id);
    Q_INVOKABLE bool remove(const QString &id);
    Q_INVOKABLE bool mapKey(const QString &id, int key, const QString &label, double x, double y);
    Q_INVOKABLE bool snapshot(const QString &id, const QString &label);
    Q_INVOKABLE bool restore(const QString &id, int index);
    Q_INVOKABLE QString localPath(const QUrl &url) const { return url.toLocalFile(); }
signals:
    void usbChecked(bool granted);
    void downloadChanged();
    void downloaded(const QString &image, const QString &edition);
    void changed();
    void progressChanged();
    void expanded(const QString &id);
    void installed(const QString &id);
    void errorChanged();
private:
    bool commit(QVariantList list, const QString &preferred);
    bool replace(const QVariantMap &row);
    bool fail(const QString &message);
    QString dir, primary, systemImage, systemEdition, lastError;
    QVariantList rows;
    QFutureWatcher<QString> job;
    QString stage, target;
    void readDisk(QVariantMap &row);
    QProcess fetch;
    QString transfer,variant;
    void runDiskJob(const QString &id,int gib,bool grow);
    bool expanding = false;
    bool writable = true;
};
