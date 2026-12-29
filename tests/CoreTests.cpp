#include "QemuLauncher.h"
#include "QmpClient.h"

#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

class CoreTests : public QObject {
    Q_OBJECT
private slots:
    void liveArguments()
    {
        QemuLauncher vm{"/tmp/my Bliss OS.iso", "/run/user/1000/test"};
        const auto args = vm.arguments();
        QCOMPARE(args.at(args.indexOf("-cdrom") + 1), vm.image);
        QVERIFY(args.contains("unix:" + vm.qmpPath() + ",server=on,wait=off"));
        QVERIFY(args.contains("user,model=virtio-net-pci,restrict=on,hostfwd=unix:/run/user/1000/test/adb.sock-:5555"));
        QCOMPARE(vm.adbSerial(), "localfilesystem:/run/user/1000/test/adb.sock");
        QCOMPARE(args.count("-nic"), 1);
        QVERIFY(!args.join(' ').contains("venus=on"));
        QVERIFY(!args.contains("-drive"));
        vm.venus = true;
        vm.memoryMb = 6144;
        vm.cores = 6;
        const auto venus = vm.arguments();
        QVERIFY(venus.contains("memory-backend-memfd,id=mem,size=6144M,share=on"));
        QCOMPARE(venus.at(venus.indexOf("-smp") + 1), "6");
        QVERIFY(venus.join(' ').contains("blob=on,venus=on"));
        QVERIFY(venus.join(' ').contains("VULKAN=virtio"));
    }

    void invalidInput()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QemuLauncher vm{dir.filePath("missing.iso"), dir.path()};
        QVERIFY(!vm.prepare().isEmpty());
        QFile image(vm.image);
        QVERIFY(image.open(QIODevice::WriteOnly));
        image.write("invalid");
        image.close();
        vm.cores = 1;
        QVERIFY(vm.prepare().contains("núcleos"));
        vm.cores = 2;
        vm.memoryMb = 81920;
        QVERIFY(vm.prepare().contains("RAM"));
        vm.memoryMb = 4096;
        QVERIFY(!vm.prepare().isEmpty());
        QCOMPARE(image.size(), 7);
    }

    void realQmp()
    {
        if (QStandardPaths::findExecutable("qemu-system-x86_64").isEmpty())
            QSKIP("QEMU ausente");
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto path = dir.filePath("qmp");
        QProcess qemu;
        qemu.start("qemu-system-x86_64", {"-nodefaults", "-display", "none", "-machine", "q35,accel=tcg",
                   "-S", "-qmp", "unix:" + path + ",server=on,wait=off"});
        QVERIFY(qemu.waitForStarted());
        QmpClient client;
        QSignalSpy ready(&client, &QmpClient::ready);
        QSignalSpy state(&client, &QmpClient::status);
        QSignalSpy events(&client, &QmpClient::event);
        client.open(path);
        QVERIFY2(ready.wait(4000), qemu.readAllStandardError().constData());
        QCOMPARE(state.first().first().toString(), "prelaunch");
        client.execute("system_reset");
        QVERIFY(events.wait(3000));
        QCOMPARE(events.first().first().toString(), "RESET");
        client.execute("quit");
        QTRY_COMPARE(qemu.state(), QProcess::NotRunning);
        QCOMPARE(qemu.exitCode(), 0);
    }
};

QTEST_GUILESS_MAIN(CoreTests)
#include "CoreTests.moc"
