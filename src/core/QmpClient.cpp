#include <QCoreApplication>
#include "QmpClient.h"

#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>

QmpClient::QmpClient()
{
    retry.setInterval(100);
    connect(&retry, &QTimer::timeout, this, [this] {
        if (++attempts > 50) {
            close();
            emit failed(QCoreApplication::translate("Emulator", "Timed out connecting to QMP."));
        } else if (socket.state() == QLocalSocket::UnconnectedState) {
            socket.connectToServer(path);
        }
    });
    connect(&socket, &QLocalSocket::readyRead, this, &QmpClient::readMessages);
    connect(&socket, &QLocalSocket::disconnected, this, [this] {
        if (!path.isEmpty())
            emit failed(QCoreApplication::translate("Emulator", "QMP disconnected."));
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
    held.clear();
    path.clear();
    retry.stop();
    socket.abort();
}

// XKB evdev keycodes are offset by 8. The first block shares PC set 1
// scan codes. Use QEMU names for the extended keys (including right Ctrl).
bool QmpClient::keyboard(int nativeScanCode, bool down)
{
    if (socket.state() != QLocalSocket::ConnectedState)
        return false;
    const int code = nativeScanCode - 8;
    static const QHash<int, QString> extended{
        {96,"kp_enter"}, {97,"ctrl_r"}, {98,"kp_divide"}, {99,"print"}, {100,"alt_r"},
        {102,"home"}, {103,"up"}, {104,"pgup"}, {105,"left"}, {106,"right"},
        {107,"end"}, {108,"down"}, {109,"pgdn"}, {110,"insert"}, {111,"delete"},
        {113,"audiomute"}, {114,"volumedown"}, {115,"volumeup"}, {119,"pause"},
        {125,"meta_l"}, {126,"meta_r"}, {127,"compose"}
    };
    QJsonObject key;
    if ((code >= 1 && code <= 83) || (code >= 86 && code <= 88))
        key = {{"type","number"}, {"data",code}};
    else if (extended.contains(code))
        key = {{"type","qcode"}, {"data",extended.value(code)}};
    else
        return false;
    if (held.contains(nativeScanCode) == down)
        return down;
    if (down)
        held.insert(nativeScanCode);
    else
        held.remove(nativeScanCode);
    const QJsonObject event{{"type","key"}, {"data",QJsonObject{{"key",key},{"down",down}}}};
    sendInput({event});
    return true;
}

void QmpClient::sendInput(const QJsonArray &events)
{
    if (socket.state() != QLocalSocket::ConnectedState)
        return;
    const QJsonObject request{{"execute","input-send-event"},
        {"arguments",QJsonObject{{"events",events}}}};
    socket.write(QJsonDocument(request).toJson(QJsonDocument::Compact) + "\r\n");
}

void QmpClient::button(const QString &name, bool down)
{
    sendInput({QJsonObject{{"type","btn"}, {"data",QJsonObject{{"button",name},{"down",down}}}}});
}

void QmpClient::motion(int x, int y, bool relative)
{
    const auto axis = [relative](const QString &name, int value) {
        return QJsonObject{{"type",relative ? "rel" : "abs"},
                           {"data",QJsonObject{{"axis",name},{"value",value}}}};
    };
    sendInput({axis("x", x), axis("y", y)});
}

void QmpClient::releaseKeys()
{
    const auto keys = held;
    for (int code : keys)
        keyboard(code, false);
    held.clear();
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
