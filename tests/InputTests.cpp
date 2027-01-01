#include "PlayerInput.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QTemporaryDir>
#include <QtTest>
#include <linux/input.h>
#include <unistd.h>

class InputTests : public QObject {
    Q_OBJECT
private slots:
    void isolatedMouse()
    {
        QTemporaryDir dir;
        QLocalServer server;
        QVERIFY(server.listen(dir.filePath("mouse.sock")));
        QmpClient qmp;
        qmp.open(server.fullServerName());
        QTRY_VERIFY(server.hasPendingConnections());
        auto *receiver=server.nextPendingConnection();
        PlayerInput input(qmp);
        input.setEnabled(true);
        input.selectPointer("test",{1000,500});
        int pipeFd[2];
        QVERIFY(::pipe(pipeFd)==0);
        input.attachPointer(pipeFd[0]);
        const input_event report[]={
            {{},EV_REL,REL_X,125}, {{},EV_REL,REL_Y,-50}, {{},EV_SYN,SYN_REPORT,0},
            {{},EV_KEY,KEY_A,1}, {{},EV_KEY,BTN_LEFT,1}, {{},EV_KEY,BTN_LEFT,0},
            {{},EV_REL,REL_WHEEL,-1}, {{},EV_SYN,SYN_REPORT,0}
        };
        QCOMPARE(::write(pipeFd[1],report,sizeof(report)),qint64(sizeof(report)));
        QByteArray stream;
        QTRY_VERIFY((stream+=receiver->readAll()).contains("wheel-down"));
        QCOMPARE(input.pointer(),QPointF(.625,.4));
        QVERIFY(stream.contains("left"));
        QVERIFY(stream.contains("abs"));
        QVERIFY(!stream.contains("key"));
        QVERIFY(input.pointerVisible());
        ::close(pipeFd[1]);
        QTRY_VERIFY(!input.pointerVisible());
    }
    void routesOnlyPlayerEvents()
    {
        QTemporaryDir dir;
        QLocalServer server;
        QVERIFY(server.listen(dir.filePath("input.sock")));
        QmpClient qmp;
        qmp.open(server.fullServerName());
        QTRY_VERIFY(server.hasPendingConnections());
        auto *receiver = server.nextPendingConnection();
        QWindow window, other;
        PlayerInput input(qmp);
        input.bind(&window);
        input.setEnabled(true);
        connect(&input, &PlayerInput::pressed, &input, [&](int key, int, int scan) {
            if (key == Qt::Key_H)
                input.mapped(scan, .25, .75);
            else
                input.key(scan, true);
        });

        // Qt-generated events have no native scan code. A real X11 event
        // carries one. Both paths should produce the same QMP key code.
        QTest::keyClick(&other, Qt::Key_X);
        QTest::keyClick(&window, Qt::Key_A);
        QKeyEvent physical(QEvent::KeyPress, Qt::Key_A, Qt::NoModifier, 38, 0, 0);
        QCoreApplication::sendEvent(&window, &physical);
        QEvent blur(QEvent::WindowDeactivate);
        QCoreApplication::sendEvent(&window, &blur);
        QTest::keyClick(&window, Qt::Key_H);
        input.setEnabled(false);
        QTest::keyClick(&window, Qt::Key_Z);
        qmp.execute("query-status");
        QByteArray stream;
        QTRY_VERIFY((stream += receiver->readAll()).contains("query-status"));

        QList<QJsonObject> events;
        for (const auto &line : stream.split('\n')) {
            const auto request = QJsonDocument::fromJson(line).object();
            for (const auto &entry : request["arguments"].toObject()["events"].toArray())
                events.append(entry.toObject());
        }
        QCOMPARE(events.size(), 8);
        for (int i = 0; i < 4; ++i) {
            QCOMPARE(events[i]["type"].toString(), "key");
            const auto data = events[i]["data"].toObject();
            QCOMPARE(data["key"].toObject()["data"].toInt(), 30);
            QCOMPARE(data["down"].toBool(), i % 2 == 0);
        }
        QCOMPARE(events[4]["data"].toObject()["value"].toInt(), 8192);
        QCOMPARE(events[5]["data"].toObject()["value"].toInt(), 24575);
        QCOMPARE(events[6]["data"].toObject()["button"].toString(), "left");
        QVERIFY(events[6]["data"].toObject()["down"].toBool());
        QVERIFY(!events[7]["data"].toObject()["down"].toBool(true));
    }
};

QTEST_MAIN(InputTests)
#include "InputTests.moc"
