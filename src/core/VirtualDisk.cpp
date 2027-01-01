#include "VirtualDisk.h"
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QTemporaryDir>
#include <cstdio>
#include <sys/stat.h>
#include <unistd.h>

namespace
{
QString run(const QString &tool, const QStringList &args, const QString &output = {}, bool allowRepairs = false)
{
    QProcess job;
    if (!output.isEmpty())
        job.setStandardOutputFile(output);
    job.start(tool, args);
    if (!job.waitForStarted())
        return QCoreApplication::translate("Emulator", "Could not start ") + tool +
               QCoreApplication::translate("Emulator", ". Check that it is installed.");
    if (!job.waitForFinished(600000)) {
        job.kill();
        job.waitForFinished();
        return QCoreApplication::translate("Emulator", "The operation timed out. Check available disk space.");
    }
    if (job.exitStatus() != QProcess::NormalExit || (job.exitCode() && !(allowRepairs && job.exitCode() == 1)))
        return QCoreApplication::translate("Emulator", "Error running ") + tool + ". " +
               QString::fromUtf8(job.readAllStandardError()).left(480);
    return {};
}
} // namespace

QString VirtualDisk::install(const QString &destination, const QString &iso, int gib,
                             const std::function<void(QString)> &progress)
{
    if (gib < 8 || gib > 128 || !QFileInfo(iso).isFile() || QFileInfo::exists(destination))
        return QCoreApplication::translate(
            "Emulator", "Check the image and disk size. Existing disks cannot be overwritten.");
    const auto parent = QFileInfo(destination).absolutePath();
    if (!QDir().mkpath(parent))
        return QCoreApplication::translate("Emulator", "Could not create the disk folder.");
    if (QStorageInfo(parent).bytesAvailable() < QFileInfo(iso).size() * 3 + 1073741824LL)
        return QCoreApplication::translate("Emulator",
                                           "Allow space for three temporary copies of the image plus 1 GiB.");
    const auto mkfs = QStandardPaths::findExecutable(
        "mke2fs",
        QProcessEnvironment::systemEnvironment().value("PATH").split(':') + QStringList{"/usr/sbin", "/sbin"});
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
    QString system;
    bool ramdisk = false;
    QProcess list;
    list.start("bsdtar", {"-tf", iso});
    if (list.waitForFinished(60000) && list.exitCode() == 0) {
        const auto entries = list.readAllStandardOutput().split('\n');
        ramdisk = entries.contains("ramdisk.img");
        for (const auto *candidate : {"system.efs", "system.sfs", "system.img"})
            if (entries.contains(candidate)) {
                system = candidate;
                break;
            }
    }
    if (system.isEmpty())
        return QCoreApplication::translate("Emulator",
                                           "Expected system.efs, system.sfs or system.img at the ISO root.");
    QStringList files{"kernel", "initrd.img", system};
    if (ramdisk)
        files << "ramdisk.img";
    for (const auto &file : files) {
        const auto target = tree + "/android/" + file;
        auto error = run("bsdtar", {"-xOf", iso, file}, target);
        if (!error.isEmpty() || !QFileInfo(target).size())
            return QCoreApplication::translate("Emulator", "Installation requires a Bliss OS image with ") +
                   file + ". " + error;
        if (file != system && !QFile::copy(target, result + "/" + file))
            return QCoreApplication::translate("Emulator", "Could not copy boot files.");
    }
    progress(QCoreApplication::translate("Emulator", "Making space for your apps…"));
    auto error = run(
        mkfs, {"-q", "-t", "ext4", "-m", "0", "-d", tree, "-L", "BlissOS", raw, QString::number(gib) + "G"});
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
        return QCoreApplication::translate("Emulator",
                                           "A disk already exists or installation could not be completed.");
    return {};
}

QString VirtualDisk::snapshot(const QString &folder, const QString &key, bool restore)
{
    return run("qemu-img", {"snapshot", "-f", "qcow2", restore ? "-a" : "-c", key, folder + "/disk.qcow2"});
}

QString VirtualDisk::expand(const QString &folder, int gib, const std::function<void(QString)> &progress)
{
    const QString disk = folder + "/disk.qcow2";
    const QFileInfo source(disk);
    if (!source.isFile() || source.isSymLink() || gib < 9 || gib > 512)
        return QCoreApplication::translate("Emulator", "Choose a larger disk up to 512 GiB.");
    QProcess info;
    info.start("qemu-img", {"info", "-f", "qcow2", "--output=json", disk});
    if (!info.waitForFinished(15000) || info.exitStatus() != QProcess::NormalExit || info.exitCode())
        return QCoreApplication::translate("Emulator",
                                           "Cannot inspect the disk. Shut down Android and try again.");
    const auto metadata = QJsonDocument::fromJson(info.readAllStandardOutput()).object();
    const qint64 bytes = qint64(gib) << 30;
    const auto original = metadata.value("virtual-size").toInteger();
    if (original <= 0 || original >= bytes)
        return QCoreApplication::translate("Emulator", "Choose a larger disk up to 512 GiB.");
    if (!metadata.value("snapshots").toArray().isEmpty() || metadata.contains("backing-filename") ||
        metadata.value("encrypted").toBool())
        return QCoreApplication::translate("Emulator",
                                           "Only standalone disks without snapshots can be expanded.");
    if (QStorageInfo(folder).bytesAvailable() < 2 * metadata.value("actual-size").toInteger() + 1073741824LL)
        return QCoreApplication::translate("Emulator",
                                           "Free space for two temporary disk copies and try again.");
    const auto paths = qEnvironmentVariable("PATH").split(':') + QStringList{"/usr/sbin", "/sbin"};
    const auto fsck = QStandardPaths::findExecutable("e2fsck", paths);
    const auto resize = QStandardPaths::findExecutable("resize2fs", paths);
    if (fsck.isEmpty() || resize.isEmpty())
        return QCoreApplication::translate("Emulator", "Install e2fsprogs and qemu-img to create disks.");
    // Only operate on a private sparse copy. Existing user data stays in place until all checks pass.
    QTemporaryDir staging(folder + "/.grow-XXXXXX");
    if (!staging.isValid())
        return staging.errorString();
    const auto raw = staging.filePath("volume.raw");
    const auto result = staging.filePath("disk.qcow2");
    progress(QCoreApplication::translate("Emulator", "Checking virtual disk…"));
    auto error = run("qemu-img", {"convert", "-f", "qcow2", "-O", "raw", disk, raw});
    if (error.isEmpty())
        error = run(fsck, {"-p", "-f", raw}, {}, true);
    if (!error.isEmpty())
        return error;
    progress(QCoreApplication::translate("Emulator", "Expanding virtual disk…"));
    QFile file(raw);
    if (!file.resize(bytes))
        return file.errorString();
    error = run(resize, {raw});
    if (error.isEmpty())
        error = run(fsck, {"-f", "-n", raw});
    if (error.isEmpty())
        error = run("qemu-img", {"convert", "-f", "raw", "-O", "qcow2", raw, result});
    if (error.isEmpty())
        error = run("qemu-img", {"check", "-f", "qcow2", result});
    if (!error.isEmpty())
        return error;
    QSaveFile size(folder + "/size");
    const QByteArray value = QByteArray::number(gib);
    const auto failed = QCoreApplication::translate("Emulator", "Could not save disk size.");
    if (!size.open(QIODevice::WriteOnly) || size.write(value) != value.size() || !size.flush())
        return failed;
    QFileInfo current(disk);
    if (current.lastModified() != source.lastModified() || current.size() != source.size() ||
        !QFile::setPermissions(result, source.permissions()))
        return failed;
    const auto old = QFile::encodeName(disk), staged = QFile::encodeName(result);
    const auto backup = QFile::encodeName(staging.filePath("before.qcow2"));
    if (::link(old.constData(), backup.constData()) || ::rename(staged.constData(), old.constData()))
        return failed;
    if (!size.commit()) {
        if (::rename(backup.constData(), old.constData()))
            staging.setAutoRemove(false);
        return failed;
    }
    return {};
}
