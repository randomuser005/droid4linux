#pragma once
#include <QObject>
#include <QFutureWatcher>
#include <QUrl>
#include <QVariantList>

class MachineStore : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList machines READ machines NOTIFY changed)
    Q_PROPERTY(QString defaultId READ defaultId NOTIFY changed)
    Q_PROPERTY(QString installedImage READ installedImage CONSTANT)
    Q_PROPERTY(QString installing READ installing NOTIFY progressChanged)
    Q_PROPERTY(QString progress READ progress NOTIFY progressChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
public:
    explicit MachineStore(const QString &directory);
    ~MachineStore() override { job.waitForFinished(); }
    QString installing() const { return target; }
    QString progress() const { return stage; }
    Q_INVOKABLE void install(const QString &id, int gib);
    QVariantList machines() const { return rows; }
    QString defaultId() const { return primary; }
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
    void changed();
    void progressChanged();
    void installed(const QString &id);
    void errorChanged();
private:
    bool commit(QVariantList list, const QString &preferred);
    bool replace(const QVariantMap &row);
    bool fail(const QString &message);
    QString dir, primary, systemImage, lastError;
    QVariantList rows;
    QFutureWatcher<QString> job;
    QString stage, target;
    void readDisk(QVariantMap &row);
    bool writable = true;
};
