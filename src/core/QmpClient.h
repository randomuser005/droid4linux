#pragma once

#include <QLocalSocket>
#include <QTimer>

class QmpClient : public QObject {
    Q_OBJECT
public:
    QmpClient();
    void open(const QString &path);
    void close();
    void execute(const QString &command);

signals:
    void ready();
    void commandError(const QString &reason);
    void failed(const QString &reason);
    void event(const QString &name);
    void status(const QString &state);

private:
    void readMessages();
    QLocalSocket socket;
    QTimer retry;
    QString path;
    int attempts = 0;
};
