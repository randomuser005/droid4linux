#include "MachineStore.h"
#include "QemuLauncher.h"
#include "QmpClient.h"
#include "Theme.h"

#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

class CoreTests : public QObject {
    Q_OBJECT
private slots:
    void profiles()
    {
        QTemporaryDir temp;
        QFile iso(temp.filePath("live.iso"));
        QVERIFY(iso.open(QIODevice::WriteOnly));
        iso.close();
        MachineStore store(temp.path());
        QVariantMap profile{{"name","First"}, {"memory",4}, {"cores",4}, {"resolution","1280x720"}, {"iso",iso.fileName()}};
        const auto first = store.save("", profile);
        QVERIFY(!first.isEmpty());
        QCOMPARE(store.defaultId(), first);
        QVERIFY(store.find(first)["internet"].toBool());
        profile["internet"] = false;
        QVERIFY(store.save("", profile).isEmpty());
        profile["name"] = "Second";
        const auto second = store.save("", profile);
        QVERIFY(store.setDefault(second));
        QVERIFY(store.mapKey(second, Qt::Key_X, "X", .25, .75));
        QVERIFY(!store.mapKey(second, Qt::Key_X, "X", 1.1, .75));
        QVERIFY(store.snapshot(second, "Initial"));
        QVERIFY(store.mapKey(second, Qt::Key_X, "", 0, 0));
        QVERIFY(store.restore(second, 0));
        MachineStore copy(temp.path());
        QCOMPARE(copy.defaultId(), second);
        QVERIFY(!copy.find(second)["internet"].toBool());
        QCOMPARE(copy.find(second)["keys"].toList().first().toMap()["x"].toDouble(), .25);
        QVERIFY(copy.find(first)["keys"].toList().isEmpty());
        QVERIFY(copy.remove(second));
        QCOMPARE(copy.defaultId(), first);

        // Removing an installed instance also deletes its virtual disk.
        const auto third = copy.save("", {{"name","Third"}, {"memory",4}, {"cores",4},
                                          {"resolution","1280x720"}, {"iso",iso.fileName()}});
        QVERIFY(!third.isEmpty());
        const auto disk = temp.filePath("vms/" + third);
        QVERIFY(QDir().mkpath(disk));
        QFile size(disk + "/size");
        QVERIFY(size.open(QIODevice::WriteOnly));
        size.write("8");
        size.close();
        QFile data(disk + "/disk.qcow2");
        QVERIFY(data.open(QIODevice::WriteOnly));
        data.write("fake disk");
        data.close();
        MachineStore reloaded(temp.path());
        QVERIFY(reloaded.find(third).contains("diskDir"));
        QCOMPARE(reloaded.find(third)["size"].toInt(), 8);
        QVERIFY(reloaded.remove(third));
        QVERIFY(!QDir(disk).exists());
        QVERIFY(reloaded.find(third).isEmpty());
        QVERIFY(QFile::exists(iso.fileName()));
    }

    void persistentDisk()
    {
        const auto image = qEnvironmentVariable("DROID4LINUX_TEST_ISO");
        if (image.isEmpty())
            QSKIP("Set DROID4LINUX_TEST_ISO to a trusted Bliss OS 16.9.7 image");
        QTemporaryDir temp(QDir::currentPath() + "/disk-test-XXXXXX");
        QVERIFY(temp.isValid());
        MachineStore store(temp.path());
        const auto id = store.save("", {{"name","Android 13"}, {"memory",4}, {"cores",4},
                                        {"resolution","1280x720"}, {"iso",image}});
        QVERIFY(!id.isEmpty());
        store.install(id, 8);
        QTRY_VERIFY_WITH_TIMEOUT(store.installing().isEmpty(), 180000);
        QVERIFY2(store.error().isEmpty(), qPrintable(store.error()));
        QemuLauncher vm{"", temp.path()};
        vm.diskDir = store.find(id)["diskDir"].toString();
        QVERIFY(!vm.diskDir.isEmpty());
        QVERIFY(vm.prepare().isEmpty());
        const auto args = vm.arguments();
        QVERIFY(!args.contains("-cdrom"));
        QVERIFY(args.contains("-drive"));
        QVERIFY(args.last().contains("SRC=/android"));
        QVERIFY(store.snapshot(id, "Before boot"));
        QVERIFY(store.restore(id, 0));
        QVERIFY(store.remove(id));
        QVERIFY(!QDir(vm.diskDir).exists());
        QVERIFY(store.find(id).isEmpty());
        QVERIFY(QFile::exists(image));
    }

    void liveArguments()
    {
        QemuLauncher vm{"/tmp/my Bliss OS.iso", "/run/user/1000/test"};
        const auto args = vm.arguments();
        QCOMPARE(args.at(args.indexOf("-cdrom") + 1), vm.image);
        QVERIFY(args.contains("unix:" + vm.qmpPath() + ",server=on,wait=off"));
        QVERIFY(args.contains("user,model=virtio-net-pci,restrict=off,hostfwd=unix:/run/user/1000/test/adb.sock-:5555"));
        QCOMPARE(vm.adbSerial(), "localfilesystem:/run/user/1000/test/adb.sock");
        QCOMPARE(args.count("-nic"), 1);
        QVERIFY(!args.join(' ').contains("venus=on"));
        QVERIFY(!args.contains("-drive"));
        QVERIFY(args.contains("virtio-mouse-pci"));
        QVERIFY(args.contains("virtio-tablet-pci"));
        QVERIFY(args.contains("ich9-intel-hda"));
        QVERIFY(args.contains("hda-output,audiodev=audio0"));
        vm.internet = false;
        QVERIFY(vm.arguments().join(' ').contains("restrict=on"));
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
        QVERIFY(vm.prepare().contains("cores"));
        vm.cores = 2;
        vm.memoryMb = 81920;
        QVERIFY(vm.prepare().contains("memory"));
        vm.memoryMb = 4096;
        QVERIFY(!vm.prepare().isEmpty());
        QCOMPARE(image.size(), 7);
    }

    void themeColors()
    {
        const auto parsed = Theme::parseKdeColors(
            "# comment\n"
            "[Colors:Window]\n"
            "BackgroundNormal=24,34,39\n"
            "ForegroundNormal=#eff0f1\n"
            "Broken=1,2\n"
            "[Colors:Selection]\n"
            "BackgroundNormal=150,60,200,128\n"
            "Invalid=300,0,0\n");
        QCOMPARE(parsed.value("Colors:Window").value("BackgroundNormal"), QColor(24, 34, 39));
        QCOMPARE(parsed.value("Colors:Window").value("ForegroundNormal"), QColor("#eff0f1"));
        QVERIFY(!parsed.value("Colors:Window").contains("Broken"));
        QCOMPARE(parsed.value("Colors:Selection").value("BackgroundNormal"), QColor(150, 60, 200, 128));
        QVERIFY(!parsed.value("Colors:Selection").contains("Invalid"));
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
        QSignalSpy errors(&client, &QmpClient::commandError);
        client.execute("cont");
        QTRY_COMPARE(events.last().first().toString(), "RESUME");
        QVERIFY(!client.keyboard(0, true));
        QVERIFY(client.keyboard(38, true));  // A
        QVERIFY(client.keyboard(38, false));
        QVERIFY(client.keyboard(105, true)); // Right Ctrl
        client.releaseKeys();
        QVERIFY(!client.keyboard(105, false));
        client.execute("query-status");
        QTRY_VERIFY(state.size() >= 2);
        QCOMPARE(errors.size(), 0);
        client.execute("quit");
        QTRY_COMPARE(qemu.state(), QProcess::NotRunning);
        QCOMPARE(qemu.exitCode(), 0);
    }
};

QTEST_GUILESS_MAIN(CoreTests)
#include "CoreTests.moc"
