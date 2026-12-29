#include <QCoreApplication>
#include "VirtualDisk.h"
#include <QDir>
#include <QProcess>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QTemporaryDir>

namespace {
QString run(const QString &tool, const QStringList &args, const QString &output = {})
{
    QProcess job;
    if (!output.isEmpty())
        job.setStandardOutputFile(output);
    job.start(tool, args);
    if (!job.waitForStarted())
        return QCoreApplication::translate("Emulator", "Could not start ") + tool + QCoreApplication::translate("Emulator", ". Check that it is installed.");
    if (!job.waitForFinished(600000)) {
        job.kill();
        job.waitForFinished();
        return QCoreApplication::translate("Emulator", "The operation timed out. Check available disk space.");
    }
    if (job.exitStatus() != QProcess::NormalExit || job.exitCode())
        return QCoreApplication::translate("Emulator", "Error running ") + tool + ". " + QString::fromUtf8(job.readAllStandardError()).left(480);
    return {};
}
}

QString VirtualDisk::install(const QString &destination, const QString &iso, int gib,
                             const std::function<void(QString)> &progress)
{
    if (gib < 8 || gib > 128 || !QFileInfo(iso).isFile() || QFileInfo::exists(destination))
        return QCoreApplication::translate("Emulator", "Check the image and disk size. Existing disks cannot be overwritten.");
    const auto parent = QFileInfo(destination).absolutePath();
    if (!QDir().mkpath(parent))
        return QCoreApplication::translate("Emulator", "Could not create the disk folder.");
    if (QStorageInfo(parent).bytesAvailable() < QFileInfo(iso).size() * 3 + 1073741824LL)
        return QCoreApplication::translate("Emulator", "Allow space for three temporary copies of the image plus 1 GiB.");
    const auto mkfs = QStandardPaths::findExecutable("mke2fs", {"/usr/sbin", "/usr/bin", "/sbin"});
    if (mkfs.isEmpty() || QStandardPaths::findExecutable("qemu-img").isEmpty())
        return QCoreApplication::translate("Emulator", "Install e2fsprogs and qemu-img to create disks.");
    QTemporaryDir stage(parent + "/.install-XXXXXX");
    if (!stage.isValid())
        return stage.errorString();
    const auto tree = stage.filePath("tree");
    const auto result = stage.filePath("result");
    const auto raw = stage.filePath("volume.raw");
    if (!QDir().mkpath(tree + "/android/data") || !QDir().mkpath(result))
        return QCoreApplication::translate("Emulator", "Could not prepare the temporary folder.");

    // Populate an ordinary sparse file without mounting or accessing host block devices.
    progress(QCoreApplication::translate("Emulator", "Copying Android…"));
    for (const QString &file : {QString("kernel"), QString("initrd.img"), QString("system.efs")}) {
        const auto target = tree + "/android/" + file;
        auto error = run("bsdtar", {"-xOf", iso, file}, target);
        if (!error.isEmpty() || !QFileInfo(target).size())
            return QCoreApplication::translate("Emulator", "Installation requires a Bliss OS image with ") + file + ". " + error;
        if (file != "system.efs" && !QFile::copy(target, result + "/" + file))
            return QCoreApplication::translate("Emulator", "Could not copy boot files.");
    }
    progress(QCoreApplication::translate("Emulator", "Making space for your apps…"));
    auto error = run(mkfs, {"-q", "-t", "ext4", "-m", "0", "-d", tree, "-L", "BlissOS",
                            raw, QString::number(gib) + "G"});
    if (!error.isEmpty())
        return error;
    progress(QCoreApplication::translate("Emulator", "Creating virtual disk…"));
    const auto disk = result + "/disk.qcow2";
    error = run("qemu-img", {"convert", "-f", "raw", "-O", "qcow2", raw, disk});
    if (!error.isEmpty())
        return error;
    progress(QCoreApplication::translate("Emulator", "Checking virtual disk…"));
    error = run("qemu-img", {"check", "-f", "qcow2", disk});
    if (!error.isEmpty())
        return error;
    QFile size(result + "/size");
    if (!size.open(QIODevice::WriteOnly) || size.write(QByteArray::number(gib)) < 1 || !size.flush())
        return QCoreApplication::translate("Emulator", "Could not save disk size.");
    size.close();
    if (!QDir().rename(result, destination))
        return QCoreApplication::translate("Emulator", "A disk already exists or installation could not be completed.");
    return {};
}

QString VirtualDisk::snapshot(const QString &folder, const QString &key, bool restore)
{
    return run("qemu-img", {"snapshot", "-f", "qcow2", restore ? "-a" : "-c", key, folder + "/disk.qcow2"});
}
