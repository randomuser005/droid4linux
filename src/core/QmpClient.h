#pragma once

#include <QLocalSocket>
#include <QTimer>
#include <QSet>

class QmpClient : public QObject {
    Q_OBJECT
public:
    QmpClient();
    void open(const QString &path);
    void close();
    bool keyboard(int nativeScanCode, bool down);
    void releaseKeys();
    void execute(const QString &command);

signals:
    void ready();
    void commandError(const QString &reason);
    void failed(const QString &reason);
    void event(const QString &name);
    void status(const QString &state);

private:
    void readMessages();
    QSet<int> held;
    QLocalSocket socket;
    QTimer retry;
    QString path;
    int attempts = 0;
};
