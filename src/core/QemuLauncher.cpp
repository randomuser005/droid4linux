#include <QCoreApplication>
#include "QemuLauncher.h"
#include "Host.h"

#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>

QString QemuLauncher::prepare() const
{
    QFileInfo iso(image);
    if (diskDir.isEmpty() && (!iso.isFile() || !iso.isReadable()))
        return QCoreApplication::translate("Emulator", "Select a readable local Bliss OS ISO.");
    if (cores < 1 || cores > Host::cores() || memoryMb < 2048 || memoryMb > Host::memory()*1024)
        return QCoreApplication::translate("Emulator", "Check the number of cores and memory available on this computer.");
    for (const auto *type : {"usb", "camera", "gpu", "mic"})
        if (!Host::has(type,options.value(type).toString()))
            return QCoreApplication::translate("Emulator","Selected device unavailable. Edit hardware and reconnect or disable it.") + " (" + type + ")";
    for (const auto &id : options.value("usbs").toStringList())
        if (!Host::has("usb",id))
            return QCoreApplication::translate("Emulator","Reconnect or deselect the USB device.")+" "+id;
    if (!Host::resolutions.contains(resolution))
        return QCoreApplication::translate("Emulator", "Invalid resolution.");
    if (runtime.isEmpty() || runtime.contains(',') || qmpPath().toUtf8().size() >= 108)
        return QCoreApplication::translate("Emulator", "The temporary path cannot be used for local connections.");
    if (!diskDir.isEmpty()) {
        for (const auto *file : {"/kernel", "/initrd.img", "/disk.qcow2"})
            if (!QFileInfo(diskDir + file).isFile())
                return QCoreApplication::translate("Emulator", "The virtual disk files are incomplete.");
        return prepareInitrd();
    }
    if (QStandardPaths::findExecutable("bsdtar").isEmpty())
        return QCoreApplication::translate("Emulator", "Install bsdtar (libarchive) to read the ISO.");

    // Only copy these two entries to fixed paths, never unpack a guest file tree.
    for (const QString &entry : {QString("kernel"), QString("initrd.img")}) {
        const QString path = runtime + "/" + entry;
        QProcess reader;
        reader.setStandardOutputFile(path);
        reader.start("bsdtar", {"-xOf", image, entry});
        if (!reader.waitForFinished(30000)) {
            reader.kill();
            reader.waitForFinished();
            return QCoreApplication::translate("Emulator", "Could not read the ISO using bsdtar.");
        }
        if (reader.exitStatus() != QProcess::NormalExit || reader.exitCode() != 0 || !QFileInfo(path).size())
            return QCoreApplication::translate("Emulator", "Incompatible ISO. Could not read ") + entry + ".";
    }
    return prepareInitrd();
}

QStringList QemuLauncher::arguments() const
{
    const bool cpu=options.value("software").toBool();
    QString gpu = QString(cpu ? "virtio-gpu-pci,xres=" : "virtio-gpu-gl-pci,xres=") + resolution.section('x', 0, 0)
        + ",yres=" + resolution.section('x', 1, 1);
    const int vram = qBound(128,options.value("vram",venus ? 2048 : 256).toInt(),4096);
    if (!cpu) gpu += ",max_hostmem=" + QString::number(vram) + "M";
    if (venus && !cpu)
        gpu += ",hostmem=" + QString::number(vram) + "M,blob=on,venus=on";
    QString cmdline = "root=/dev/ram0 quiet SRC= DATA= HWC=drm_minigbm GRALLOC=minigbm";
    if (options.value("legacy").toBool())
        cmdline = "root=/dev/ram0 quiet SRC= DATA= androidboot.hardware=android_x86_64";
    // Bliss OS uses the video argument to configure drm_minigbm at boot.
    // Avoid an intermediate framebuffer sized to the initial SDL client area.
    if (!options.value("legacy").toBool() && Host::resolutions.contains(resolution)) {
        const int requested=options.value("refresh").toInt();
        const int rate=QList<int>{30,60,75,90,120,144,165,240}.contains(requested)
            ? requested : qBound(30,options.value("hostHz",60).toInt(),240);
        // The 720p EDID mode can round below 60 Hz. Bliss then rejects
        // every mode and SurfaceFlinger repeatedly aborts during startup.
        if (resolution == "1280x720" && rate == 60)
            gpu += ",edid=off";
        cmdline+=" video="+resolution+"@"+QString::number(rate);
    }
    if (venus && !cpu)
        cmdline += " VULKAN=virtio";
    if (cpu) cmdline += " HWACCEL=0";
    const auto boot = diskDir.isEmpty() ? runtime : diskDir;
    const bool usePat = venus && !cpu && honorGuestPat;
    const auto overlay = compatInitrd();
    QStringList args{
        "-name", "droid4linux",
        "-machine", "q35,memory-backend=mem,vmport=off",
        "-accel", usePat ? "kvm,honor-guest-pat=on" : "kvm",
        "-cpu", "host", "-smp", QString::number(cores), "-m", QString::number(memoryMb),
        "-object", QString("memory-backend-memfd,id=mem,size=%1M,share=on").arg(memoryMb),
        "-nodefaults", "-device", gpu, "-display", cpu ? "sdl,gl=off" : "sdl,gl=on",
        "-audiodev", "sdl,id=audio0", "-device", "ich9-intel-hda",
        "-device", "hda-output,audiodev=audio0",
        "-device", "virtio-mouse-pci", "-device", "virtio-tablet-pci",
        "-nic", QString("user,model=virtio-net-pci,restrict=%1,hostfwd=unix:").arg(internet ? "off" : "on") + runtime + "/adb.sock-:5555",
        "-kernel", boot + "/kernel", "-initrd", !overlay.isEmpty() && QFileInfo::exists(overlay) ? overlay : boot + "/initrd.img",
        "-qmp", "unix:" + qmpPath() + ",server=on,wait=off"
    };
    const auto mic = options.value("mic").toString();
    if (!mic.isEmpty()) {
        args[args.indexOf("sdl,id=audio0")] = "pa,id=audio0" + (mic=="default" ? QString() : ",in.name="+mic);
        args[args.indexOf("hda-output,audiodev=audio0")] = "hda-duplex,audiodev=audio0";
    }
    auto devices=options.value("usbs").toStringList();
    devices << options.value("camera").toString() << options.value("usb").toString();
    devices.removeDuplicates();
    for (const auto &device : devices) {
        if (device.isEmpty()) continue;
        if (!args.contains("qemu-xhci")) args << "-device" << "qemu-xhci";
        args << "-device" << "usb-host,hostbus=" + device.section('-',0,0)
                + ",hostport=" + device.section('/',0,0).section('-',1)
                + ",vendorid=0x" + device.section('/',1).section(':',0,0)
                + ",productid=0x" + device.section(':',1);
    }
    if (diskDir.isEmpty()) {
        args << "-cdrom" << image;
    } else {
        cmdline.replace("SRC= ", "SRC=/android ");
        QString path = diskDir + "/disk.qcow2";
        args << "-drive" << "file=" + path.replace(",", ",,") + ",if=virtio,format=qcow2,cache=writeback,discard=unmap";
    }
    return args << "-append" << cmdline;
}
