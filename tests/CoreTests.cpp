#include "MachineStore.h"
#include "QemuLauncher.h"
#include "QmpClient.h"
#include "Theme.h"
#include "SharedFiles.h"
#include "FrameMeter.h"
#include "GuestDisplay.h"
#include "VirtualDisk.h"
#include "Venus.h"

#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

class CoreTests : public QObject {
    Q_OBJECT
private slots:
    void guestDisplay()
    {
        QCOMPARE(GuestDisplay::fit({1201,743},0), QSize(1200,742));
        QCOMPARE(GuestDisplay::fit({1201,743},1), QSize(742,1200));
        QCOMPARE(GuestDisplay::fit({720,1280},0), QSize(720,1280));
        QCOMPARE(GuestDisplay::fit({720,1280},2), QSize(1280,720));
        QCOMPARE(GuestDisplay::fit({7680,4320},0), QSize(3840,2160));
        QCOMPARE(GuestDisplay::resumedPackage("  topResumedActivity=ActivityRecord{c031 u0 com.example.test/.Main t12}"), "com.example.test");
        QCOMPARE(GuestDisplay::resumedPackage("mResumedActivity: ActivityRecord{f1 u11 com.other/app.Screen t2}"), "com.other");
        QVERIFY(GuestDisplay::resumedPackage("mResumedActivity: null").isEmpty());
    }
    void frameStats()
    {
        QCOMPARE(FrameMeter::total(" Total frames count: 457\n Total frames count: 3\n"),457);
        QCOMPARE(FrameMeter::total("0\t0\t0"),-1);
        QCOMPARE(FrameMeter::rate(457,517,1000),60);
        QCOMPARE(FrameMeter::rate(480,480,1050),0);
        QCOMPARE(FrameMeter::rate(455,80,1000),-1);
        QCOMPARE(FrameMeter::rate(-1,40,1000),-1);
        QCOMPARE(FrameMeter::rate(0,216,1500),144);
        QemuLauncher vm;
        vm.options["refresh"]=144;
        vm.resolution="1920x1080";
        QVERIFY(vm.arguments().last().contains("video=1920x1080@144"));
        vm.options["legacy"]=true;
        QVERIFY(!vm.arguments().last().contains("video="));
    }
    void folderAccess()
    {
        QTemporaryDir dir;
        const auto ro=dir.filePath("one/shared"), rw=dir.filePath("two/shared");
        QVERIFY(QDir().mkpath(ro));
        QVERIFY(QDir().mkpath(rw));
        QFile sample(ro+"/sample");
        QVERIFY(sample.open(QFile::WriteOnly));
        sample.write("original");
        sample.close();
        QVERIFY(QFile::link(sample.fileName(),rw+"/shortcut"));
        SharedFiles shares({QVariantMap{{"path",ro}},QVariantMap{{"path",rw},{"write",true}}});
        auto roots=QJsonDocument::fromJson(shares.reply("list root 0 0")).array();
        QCOMPARE(roots.size(),2);
        QVERIFY(!roots.at(0)["write"].toBool());
        QVERIFY(roots.at(1)["write"].toBool());
        QCOMPARE(roots.at(1)["name"].toString(),"shared (2)");
        const auto a=roots.at(0)["id"].toString().toLatin1(), b=roots.at(1)["id"].toString().toLatin1();
        auto child=[](QByteArray parent,QByteArray name) {
            return (QByteArray::fromBase64(parent,QByteArray::Base64UrlEncoding)+char(0)+name)
                .toBase64(QByteArray::Base64UrlEncoding|QByteArray::OmitTrailingEquals);
        };
        auto file=child(a,"sample");
        QCOMPARE(shares.reply("read "+file+" 0 8"),"original");
        for (QByteArray op: {"write","truncate","delete","rename","mkdir","create"}) {
            QVERIFY(shares.reply(op+" "+file+" 0 YQ").isNull());
            QVERIFY(shares.reply(op+" "+a+" 0 YQ").isNull());
        }
        QVERIFY(shares.reply("read "+child(b,"shortcut")+" 0 8").isNull());
        QVERIFY(shares.reply("truncate "+child(b,"shortcut")+" 0 0").isNull());
        QVERIFY(shares.reply("create "+child(b,"..")+" 0 YQ").isNull());
        QVERIFY(shares.reply("delete "+b+" 0 0").isNull());
        auto id=shares.reply("create "+b+" 0 YQ");
        QCOMPARE(id,child(b,"a"));
        QCOMPARE(shares.reply("write "+id+" 0 eHl6"),"ok");
        QCOMPARE(shares.reply("read "+id+" 0 3"),"xyz");
        QCOMPARE(shares.reply("truncate "+id+" 0 0"),"ok");
        QCOMPARE(shares.reply("rename "+id+" 0 Yg"),child(b,"b"));
        QCOMPARE(shares.reply("delete "+child(b,"b")+" 0 0"),"ok");
        QCOMPARE(shares.reply("read "+file+" 0 8"),"original");
    }
    void deviceOptions()
    {
        QemuLauncher vm;
        vm.options={{"usbs",QStringList{"1-2/1234:0001","1-3/1234:0002"}},{"software",true}};
        const auto args=vm.arguments();
        QCOMPARE(args.count("qemu-xhci"),1);
        QCOMPARE(args.filter("usb-host,").size(),2);
        QVERIFY(args.contains("sdl,gl=off"));
        QVERIFY(args.join(" ").contains("HWACCEL=0"));
        QVERIFY(!args.join(" ").contains("virtio-gpu-gl"));
    }
    void instanceHardware()
    {
        QTemporaryDir temp;
        QFile iso(temp.filePath("old.iso"));
        QVERIFY(iso.open(QIODevice::WriteOnly));
        iso.close();
        MachineStore store(temp.path());
        QVariantMap profile{{"name","Portrait"},{"memory",2},{"cores",1},{"resolution","720x1280"},
                            {"iso",iso.fileName()},{"clipboard",true},{"vram",512},{"folder",temp.path()}};
        auto first=store.save("",profile);
        QVERIFY(!first.isEmpty());
        QVERIFY(store.floating(first,true));
        QVariantMap binding{{"mode","repeat"},{"key",Qt::Key_T},{"x",.4},{"y",.5},{"amount",5},{"label","T"}};
        QVERIFY(store.saveControls(first,"com.test.app",{binding}));
        QVERIFY(store.snapshot(first,"Initial"));
        profile["clipboard"]=false;
        profile["vram"]=128;
        QVERIFY(!store.find(first)["folders"].toList().first().toMap()["write"].toBool());
        profile.remove("folder");
        profile["folders"]=QVariantList{};
        profile["refresh"]=90;
        profile["dynamicResolution"]=true;
        QVERIFY(!store.save(first,profile).isEmpty());
        profile["name"]="Second";
        profile["arm64Compat"]=false;
        profile["armTranslator"]="houdini";
        profile["houdiniZip"]=temp.filePath("Houdini 14.zip");
        auto second=store.save("",profile);
        QVERIFY(!second.isEmpty());
        QVERIFY(store.restore(first,0));
        MachineStore saved(temp.path());
        QCOMPARE(saved.find(first)["appKeys"].toMap()["com.test.app"].toList().first().toMap()["amount"].toInt(),5);
        QVERIFY(saved.find(first)["folders"].toList().isEmpty());
        QVERIFY(saved.find(second)["dynamicResolution"].toBool());
        QVERIFY(!saved.find(first)["dynamicResolution"].toBool());
        QCOMPARE(saved.find(second)["refresh"].toInt(),90);
        QVERIFY(saved.find(first).value("arm64Compat",true).toBool());
        QCOMPARE(saved.find(second).value("arm64Compat",true).toBool(),false);
        QVERIFY(!saved.find(first).contains("houdiniZip"));
        QCOMPARE(saved.find(second).value("armTranslator").toString(), "houdini");
        QCOMPARE(saved.find(second).value("houdiniZip"), profile.value("houdiniZip"));
        QCOMPARE(saved.find(first)["vram"].toInt(),512);
        QVERIFY(!saved.find(first)["clipboard"].toBool());
        QVERIFY(saved.find(first)["floating"].toBool());
        QVERIFY(saved.find(second)["keys"].toList().isEmpty());
        QVERIFY(!saved.find(second)["clipboard"].toBool());
        QVERIFY(!saved.find(second)["floating"].toBool());
        profile["cores"]=store.maxCores()+1;
        QVERIFY(store.save(second,profile).isEmpty());
        profile["cores"]=1;
        profile["memory"]=store.maxMemory()+1;
        QVERIFY(store.save(second,profile).isEmpty());
        QemuLauncher vm;
        vm.options={{"camera","1-3.2/0781:6150"},{"mic","sample"},{"vram",512},{"legacy",true}};
        const auto args=vm.arguments();
        QVERIFY(args.contains("pa,id=audio0,in.name=sample"));
        QVERIFY(args.contains("hda-duplex,audiodev=audio0"));
        QVERIFY(args.contains("usb-host,hostbus=1,hostport=3.2,vendorid=0x0781,productid=0x6150"));
        QVERIFY(args.join(' ').contains("max_hostmem=512M"));
        QVERIFY(!args.last().contains("minigbm"));
    }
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
        QVariantMap binding{{"key",Qt::Key_X},{"label","X"},{"x",.25},{"y",.75}};
        QVERIFY(store.saveControls(second, "org.one", {binding}));
        binding["x"] = .5;
        QVERIFY(store.saveControls(second, "org.two", {binding}));
        QVERIFY(!store.saveControls(second, "", {binding}));
        QVERIFY(!store.saveControls(second, "org.one/.Activity", {binding}));
        QVERIFY(!store.saveControls(second, "org.one", {binding,binding}));
        binding["x"] = 1.1;
        QVERIFY(!store.saveControls(second, "org.one", {binding}));
        QVERIFY(store.snapshot(second, "Initial"));
        QVERIFY(store.saveControls(second, "org.one", {}));
        QVERIFY(!store.find(second)["appKeys"].toMap().contains("org.one"));
        QVERIFY(store.find(second)["appKeys"].toMap().contains("org.two"));
        QVERIFY(store.restore(second, 0));
        MachineStore copy(temp.path());
        QCOMPARE(copy.defaultId(), second);
        QVERIFY(!copy.find(second)["internet"].toBool());
        const auto maps = copy.find(second)["appKeys"].toMap();
        QCOMPARE(maps.value("org.one").toList().first().toMap()["x"].toDouble(), .25);
        QCOMPARE(maps.value("org.two").toList().first().toMap()["x"].toDouble(), .5);
        QVERIFY(copy.find(first)["appKeys"].toMap().isEmpty());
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
        vm.venus = true;
        QFile initrd(vm.diskDir + "/initrd.img");
        QVERIFY(initrd.open(QIODevice::ReadOnly));
        const auto original = initrd.readAll();
        QVERIFY(vm.prepare().isEmpty());
        if (QCryptographicHash::hash(original, QCryptographicHash::Sha256).toHex() ==
            "f350030b9056d550daa9ea3a96ab0d91c7115c1052699fdfe0a500f0fc27ba23") {
            QFile overlay(vm.compatInitrd());
            QVERIFY(overlay.open(QIODevice::ReadOnly));
            const auto data = overlay.readAll();
            QVERIFY(data.startsWith(original));
            QVERIFY(data.mid((original.size()+3) & ~3, 6) == "070701");
            QVERIFY(data.contains("scripts/9-droid4linux"));
            QVERIFY(data.contains("TRAILER!!!"));
            QVERIFY(data.contains("libndk_translation.so"));
            QVERIFY(data.contains("vulkan.virtio.so"));
            QVERIFY(vm.arguments().contains(overlay.fileName()));
            QVERIFY(initrd.seek(0));
            QCOMPARE(initrd.readAll(), original);
            vm.venus = false;
            QFile armOnly(vm.compatInitrd());
            QVERIFY(armOnly.open(QIODevice::ReadOnly));
            const auto armData = armOnly.readAll();
            QVERIFY(armData.contains("libndk_translation.so"));
            QVERIFY(!armData.contains("vulkan.virtio.so"));
            QVERIFY(vm.arguments().contains(armOnly.fileName()));
            vm.options["arm64Compat"] = false;
            QVERIFY(vm.arguments().contains(initrd.fileName()));
            vm.venus = true;
            QVERIFY(vm.prepare().isEmpty());
            QFile venusOnly(vm.compatInitrd());
            QVERIFY(venusOnly.open(QIODevice::ReadOnly));
            const auto venusData = venusOnly.readAll();
            QVERIFY(!venusData.contains("libndk_translation.so"));
            QVERIFY(venusData.contains("vulkan.virtio.so"));
            QVERIFY(vm.arguments().contains(venusOnly.fileName()));
            vm.options["armTranslator"] = "houdini";
            vm.options["arm64Compat"] = true;
            QVERIFY(vm.compatInitrd().endsWith("/venus-houdini-initrd.img"));
            QVERIFY(!vm.prepare().isEmpty());
            QFile invalid(temp.filePath("invalid.zip"));
            QVERIFY(invalid.open(QIODevice::WriteOnly));
            QVERIFY(invalid.resize(75152963));
            invalid.close();
            vm.options["houdiniZip"] = invalid.fileName();
            QVERIFY(!vm.prepare().isEmpty());
            QVERIFY(!QFile::exists(vm.compatInitrd()));
            const auto verified = qEnvironmentVariable("DROID4LINUX_TEST_HOUDINI");
            if (!verified.isEmpty()) {
                vm.options["houdiniZip"] = verified;
                QVERIFY(vm.prepare().isEmpty());
                QFile combined(vm.compatInitrd());
                QVERIFY(combined.open(QIODevice::ReadOnly));
                QVERIFY(combined.seek(combined.size() - 8192));
                const auto tail = combined.readAll();
                QVERIFY(tail.contains("libhoudini.so"));
                QVERIFY(tail.contains("vulkan.virtio.so"));
                QVERIFY(!tail.contains("d4l-arm64.so"));
                QVERIFY(vm.arguments().contains(combined.fileName()));
            }
            vm.options["legacy"] = true;
            QVERIFY(vm.prepare().isEmpty());
            QVERIFY(vm.arguments().contains(initrd.fileName()));
        }
        auto disk=vm.diskDir+"/disk.qcow2";
        auto reject=[](QString){};
        QVERIFY(!VirtualDisk::expand(vm.diskDir,7,reject).isEmpty());
        store.expandDisk(id,10);
        QTRY_VERIFY_WITH_TIMEOUT(store.installing().isEmpty(),180000);
        QVERIFY2(store.error().isEmpty(),qPrintable(store.error()));
        QCOMPARE(store.find(id)["size"].toInt(),10);
        const auto raw=temp.filePath("expanded.raw");
        QCOMPARE(QProcess::execute("qemu-img",{"convert","-f","qcow2","-O","raw",disk,raw}),0);
        QCOMPARE(QFileInfo(raw).size(),10LL<<30);
        QProcess check;
        check.start("debugfs",{"-R","stat /android/data",raw});
        QVERIFY(check.waitForFinished());
        QVERIFY(check.readAllStandardOutput().contains("Type: directory"));
        check.start("dumpe2fs",{"-h",raw});
        QVERIFY(check.waitForFinished());
        const auto stats=QString::fromLatin1(check.readAllStandardOutput());
        auto value=[&](const QString &name){return QRegularExpression(name+":\\s+(\\d+)").match(stats).captured(1).toLongLong();};
        QCOMPARE(value("Block size")*value("Block count"),10LL<<30);
        QVERIFY(store.snapshot(id, "Before boot"));
        QVERIFY(!VirtualDisk::expand(vm.diskDir,12,reject).isEmpty());
        QVERIFY(store.restore(id, 0));
        QVERIFY(store.remove(id));
        QVERIFY(!QDir(vm.diskDir).exists());
        QVERIFY(store.find(id).isEmpty());
        QVERIFY(QFile::exists(image));
    }

    void venusDetection()
    {
        QVERIFY(Venus::accelerated("Vulkan: Virtio-GPU Venus (NVIDIA GeForce RTX 4060 Ti)"));
        QVERIFY(!Venus::accelerated("Vulkan: Virtio-GPU Venus (llvmpipe)"));
        QVERIFY(!Venus::accelerated("Vulkan: SwiftShader"));
        QVERIFY(!Venus::accelerated("Vulkan: N/A"));
        QVERIFY(!Venus::accelerated("Vulkan-HAL: virtio"));
        QVERIFY(!Venus::accelerated("GLES: Mesa, virgl (NVIDIA)"));
    }

    void unknownInitrd()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QFile file(dir.filePath("initrd.img"));
        QVERIFY(file.open(QIODevice::WriteOnly));
        QVERIFY(file.resize(8492807));
        file.close();
        QemuLauncher vm{"", dir.path()};
        vm.diskDir = dir.path();
        for (const auto *name : {"kernel", "disk.qcow2"}) {
            QFile stub(dir.filePath(name));
            QVERIFY(stub.open(QFile::WriteOnly));
        }
        vm.venus = true;
        QVERIFY(vm.prepare().isEmpty());
        QVERIFY(!QFile::exists(vm.compatInitrd()));
        QVERIFY(vm.arguments().contains(file.fileName()));
        QCOMPARE(file.size(), 8492807);
        vm.options["armTranslator"] = "houdini";
        QVERIFY(!vm.prepare().isEmpty());
        QVERIFY(!QFile::exists(vm.compatInitrd()));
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
        QVERIFY(venus.join(' ').contains("edid=off"));
        QVERIFY(venus.contains("kvm"));
        vm.honorGuestPat = true;
        QVERIFY(vm.arguments().contains("kvm,honor-guest-pat=on"));
        vm.venus = false;
        QVERIFY(vm.arguments().contains("kvm"));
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
        vm.cores = 0;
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
