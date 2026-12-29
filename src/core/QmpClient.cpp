#include "QmpClient.h"

#include <QJsonDocument>
#include <QJsonObject>

QmpClient::QmpClient()
{
    retry.setInterval(100);
    connect(&retry, &QTimer::timeout, this, [this] {
        if (++attempts > 50) {
            close();
            emit failed("Tempo esgotado ao conectar ao QMP.");
        } else if (socket.state() == QLocalSocket::UnconnectedState) {
            socket.connectToServer(path);
        }
    });
    connect(&socket, &QLocalSocket::readyRead, this, &QmpClient::readMessages);
    connect(&socket, &QLocalSocket::disconnected, this, [this] {
        if (!path.isEmpty())
            emit failed("QMP desconectado.");
    });
}

void QmpClient::open(const QString &name)
{
    close();
    path = name;
    attempts = 0;
    retry.start();
}

void QmpClient::close()
{
    path.clear();
    retry.stop();
    socket.abort();
}

void QmpClient::execute(const QString &command)
{
    const QJsonObject request{{"execute", command}, {"id", command}};
    socket.write(QJsonDocument(request).toJson(QJsonDocument::Compact) + "\r\n");
}

void QmpClient::readMessages()
{
    while (socket.canReadLine()) {
        const auto msg = QJsonDocument::fromJson(socket.readLine()).object();
        if (msg.contains("QMP")) {
            execute("qmp_capabilities");
        } else if (msg.contains("error")) {
            emit commandError(msg["error"].toObject()["desc"].toString());
        } else if (msg.contains("event")) {
            emit event(msg["event"].toString());
        } else if (msg["id"] == "qmp_capabilities" && msg.contains("return")) {
            execute("query-status");
        } else if (msg["id"] == "query-status" && msg["return"].isObject()) {
            retry.stop();
            emit status(msg["return"].toObject()["status"].toString());
            emit ready();
        }
    }
}
