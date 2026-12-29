#include <QCoreApplication>
#include "QemuLauncher.h"

#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>

QString QemuLauncher::prepare() const
{
    QFileInfo iso(image);
    if (diskDir.isEmpty() && (!iso.isFile() || !iso.isReadable()))
        return QCoreApplication::translate("Emulator", "Select a readable local Bliss OS ISO.");
    if (cores < 2 || cores > 16 || memoryMb < 2048 || memoryMb > 16384)
        return QCoreApplication::translate("Emulator", "Use 2 to 16 cores and 2 to 16 GiB of memory.");
    if (!QStringList{"1280x720", "1600x900", "1920x1080"}.contains(resolution))
        return QCoreApplication::translate("Emulator", "Invalid resolution.");
    if (runtime.isEmpty() || runtime.contains(',') || qmpPath().toUtf8().size() >= 108)
        return QCoreApplication::translate("Emulator", "The temporary path cannot be used for local connections.");
    if (!diskDir.isEmpty()) {
        for (const auto *file : {"/kernel", "/initrd.img", "/disk.qcow2"})
            if (!QFileInfo(diskDir + file).isFile())
                return QCoreApplication::translate("Emulator", "The virtual disk files are incomplete.");
        return {};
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
    return {};
}

QStringList QemuLauncher::arguments() const
{
    QString gpu = "virtio-gpu-gl-pci,xres=" + resolution.section('x', 0, 0)
        + ",yres=" + resolution.section('x', 1, 1);
    if (venus)
        gpu += ",hostmem=2G,blob=on,venus=on";
    QString cmdline = "root=/dev/ram0 quiet SRC= DATA= HWC=drm_minigbm GRALLOC=minigbm";
    if (venus)
        cmdline += " VULKAN=virtio";
    const auto boot = diskDir.isEmpty() ? runtime : diskDir;
    QStringList args{
        "-name", "droid4linux",
        "-machine", "q35,accel=kvm,memory-backend=mem,vmport=off",
        "-cpu", "host", "-smp", QString::number(cores), "-m", QString::number(memoryMb),
        "-object", QString("memory-backend-memfd,id=mem,size=%1M,share=on").arg(memoryMb),
        "-nodefaults", "-device", gpu, "-display", "sdl,gl=on",
        "-audiodev", "sdl,id=audio0", "-device", "ich9-intel-hda",
        "-device", "hda-output,audiodev=audio0",
        "-device", "virtio-keyboard-pci", "-device", "virtio-mouse-pci", "-device", "virtio-tablet-pci",
        "-nic", QString("user,model=virtio-net-pci,restrict=%1,hostfwd=unix:").arg(internet ? "off" : "on") + runtime + "/adb.sock-:5555",
        "-kernel", boot + "/kernel", "-initrd", boot + "/initrd.img",
        "-qmp", "unix:" + qmpPath() + ",server=on,wait=off"
    };
    if (diskDir.isEmpty()) {
        args << "-cdrom" << image;
    } else {
        cmdline.replace("SRC= ", "SRC=/android ");
        QString path = diskDir + "/disk.qcow2";
        args << "-drive" << "file=" + path.replace(",", ",,") + ",if=virtio,format=qcow2,cache=writeback,discard=unmap";
    }
    return args << "-append" << cmdline;
}
