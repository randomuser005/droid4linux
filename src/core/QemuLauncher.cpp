#include "QemuLauncher.h"

#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>

QString QemuLauncher::prepare() const
{
    QFileInfo iso(image);
    if (!iso.isFile() || !iso.isReadable())
        return "Selecione uma ISO local legível do Bliss OS.";
    if (cores < 2 || cores > 16 || memoryMb < 2048 || memoryMb > 16384)
        return "Use de 2 a 16 núcleos e de 2 a 16 GiB de RAM.";
    if (runtime.isEmpty() || runtime.contains(',') || qmpPath().toUtf8().size() >= 108)
        return "Diretório temporário inválido para sockets UNIX.";
    if (QStandardPaths::findExecutable("bsdtar").isEmpty())
        return "Instale bsdtar (libarchive) para ler a ISO.";

    // Only copy these two entries to fixed paths, never unpack a guest file tree.
    for (const QString &entry : {QString("kernel"), QString("initrd.img")}) {
        const QString path = runtime + "/" + entry;
        QProcess reader;
        reader.setStandardOutputFile(path);
        reader.start("bsdtar", {"-xOf", image, entry});
        if (!reader.waitForFinished(30000)) {
            reader.kill();
            reader.waitForFinished();
            return "Falha ao ler a ISO com bsdtar.";
        }
        if (reader.exitStatus() != QProcess::NormalExit || reader.exitCode() != 0 || !QFileInfo(path).size())
            return "ISO incompatível. Falha ao ler " + entry + ".";
    }
    return {};
}

QStringList QemuLauncher::arguments() const
{
    QString gpu = "virtio-gpu-gl-pci,xres=1280,yres=720";
    if (venus)
        gpu += ",hostmem=2G,blob=on,venus=on";
    QString cmdline = "root=/dev/ram0 quiet SRC= DATA= HWC=drm_minigbm GRALLOC=minigbm";
    if (venus)
        cmdline += " VULKAN=virtio";
    return {
        "-name", "droid4linux",
        "-machine", "q35,accel=kvm,memory-backend=mem,vmport=off",
        "-cpu", "host", "-smp", QString::number(cores), "-m", QString::number(memoryMb),
        "-object", QString("memory-backend-memfd,id=mem,size=%1M,share=on").arg(memoryMb),
        "-nodefaults", "-device", gpu, "-display", "sdl,gl=on",
        "-device", "virtio-keyboard-pci", "-device", "virtio-tablet-pci",
        "-nic", "user,model=virtio-net-pci,restrict=on,hostfwd=unix:" + runtime + "/adb.sock-:5555",
        "-cdrom", image, "-kernel", runtime + "/kernel", "-initrd", runtime + "/initrd.img",
        "-append", cmdline,
        "-qmp", "unix:" + qmpPath() + ",server=on,wait=off"
    };
}
