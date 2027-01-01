#include <QCoreApplication>
#include "MachineStore.h"
#include "GuestDisplay.h"
#include "VirtualDisk.h"
#include <QtConcurrentRun>

#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QUuid>
#include <cmath>

namespace {
QVariantMap readObject(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(file.readAll()).object().toVariantMap();
}

const QStringList hardware{"memory", "cores", "resolution", "dynamicResolution", "venus", "internet", "software",
    "gpu", "vram", "usbs", "camera", "mic", "folders", "clipboard", "legacy", "arm64Compat", "armTranslator", "houdiniZip", "refresh", "density", "mouse"};

void migrateDevices(QVariantMap &row)
{
    auto usb = row.take("usb").toString();
    auto folder = row.take("folder").toString();
    if (!row.contains("usbs") && !usb.isEmpty()) row["usbs"] = QStringList{usb};
    if (!row.contains("folders") && !folder.isEmpty())
        row["folders"] = QVariantList{QVariantMap{{"path",folder},{"write",false}}};
}

QString imageName(const QString &path, const QString &label)
{
    const QFileInfo file(path);
    if (file.baseName()=="735cb962ec6bd92b62eb82a812831a38d79a0dfdf12b7973d2d0f7ab001ba68e")
        return "Bliss OS 16.9.7 · FOSS";
    if (file.baseName()=="17137711fb42236640ac6fe4421fcb3bd15710065fcf75c20807c018f42e3751")
        return "Bliss OS 16.9.7 · Google Play";
    if (label.isEmpty() || label=="Local image" || label=="Imagem local" || label=="Bliss OS")
        return file.fileName();
    return label;
}

bool valid(const QVariantMap &m)
{
    const int ram = m.value("memory").toInt(), cores = m.value("cores").toInt();
    return !m.value("name").toString().trimmed().isEmpty()
        && ram >= 2 && ram <= 16 && cores >= 1 && cores <= 16
        && Host::resolutions.contains(m.value("resolution").toString());
}
}

MachineStore::MachineStore(const QString &directory) : dir(directory)
{
    connect(&fetch,&QProcess::readyReadStandardError,this,[this] {
        transfer = QString::fromUtf8(fetch.readAllStandardError()).trimmed().section('\n',-1);
        emit downloadChanged();
    });
    connect(&fetch,&QProcess::finished,this,[this](int code,QProcess::ExitStatus status) {
        auto path = QString::fromUtf8(fetch.readAllStandardOutput()).trimmed();
        if (code==0 && status==QProcess::NormalExit && QFileInfo(path).isFile()) {
            transfer.clear();
            emit downloaded(path,"Bliss OS 16.9.7 · " + (variant=="gapps" ? QString("Google Play") : QString("FOSS")));
        } else if (status==QProcess::CrashExit) transfer.clear();
        emit downloadChanged();
    });
    connect(&fetch,&QProcess::errorOccurred,this,[this](QProcess::ProcessError err) {
        if (err==QProcess::FailedToStart) {
            transfer = QCoreApplication::translate("Emulator","Run the latest installer first.");
            emit downloadChanged();
        }
    });
    connect(&job, &QFutureWatcherBase::finished, this, [this] {
        const auto id = target;
        const bool grew=expanding;
        expanding=false;
        target.clear();
        stage.clear();
        emit progressChanged();
        if (!job.result().isEmpty()) {
            fail(job.result());
            return;
        }
        auto row = find(id);
        if (row.isEmpty())
            return;
        readDisk(row);
        if (replace(row)) {
            if (grew) emit expanded(id);
            else emit installed(id);
        }
    });
    const auto setup = readObject(dir + "/installation.json");
    systemImage = setup.value("iso").toString();
    const auto source = setup.value("source").toString();
    systemEdition = source=="gapps" ? "Bliss OS 16.9.7 · Google Play" :
                    source=="foss" ? "Bliss OS 16.9.7 · FOSS" : imageName(systemImage,setup.value("imageName").toString());
    const auto path = dir + "/machines.json";
    if (QFileInfo::exists(path)) {
        const auto state = readObject(path);
        rows = state.value("machines").toList();
        primary = state.value("default").toString();
        writable = state.value("schema").toInt() == 1 && (rows.isEmpty() || !find(primary).isEmpty());
        QSet<QString> ids;
        for (const auto &item : std::as_const(rows)) {
            const auto row = item.toMap();
            const auto id = row.value("id").toString();
            if (!valid(row) || QUuid(id).isNull() || ids.contains(id))
                writable = false;
            ids.insert(id);
        }
        if (!writable) {
            rows.clear();
            primary.clear();
            fail(QCoreApplication::translate("Emulator", "Could not read machines.json. The original file was preserved."));
        }
    } else if (!systemImage.isEmpty()) {
        save("", {{"name", source == "local" ? QCoreApplication::translate("Emulator", "My Android") : "Android 13"},
                  {"iso", systemImage}, {"installed", true},
                  {"memory", qMin(maxMemory(),setup.value("memory", 4).toInt())}, {"cores", qMin(maxCores(),setup.value("cores", 4).toInt())},
                  {"venus", setup.value("venus")},
                  {"resolution", "1280x720"}});
    }
    for (auto &item : rows) {
        auto row = item.toMap();
        if (row.value("internet").isNull()) row["internet"] = true;
        row.remove("separate");
        migrateDevices(row);
        const auto iso = row.value("iso").toString();
        row["edition"] = iso==systemImage ? systemEdition : imageName(iso,row.value("edition").toString());
        readDisk(row);
        item = row;
    }
}

bool MachineStore::fail(const QString &message)
{
    lastError = message;
    emit errorChanged();
    return false;
}

bool MachineStore::commit(QVariantList list, const QString &preferred)
{
    if (!writable || !QDir().mkpath(dir))
        return fail(QCoreApplication::translate("Emulator", "Could not save instances in ") + dir);
    const QJsonObject state{{"schema", 1}, {"machines", QJsonValue::fromVariant(list)}, {"default", preferred}};
    const auto bytes = QJsonDocument(state).toJson();
    QSaveFile file(dir + "/machines.json");
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
        return fail(file.errorString());
    rows = list;
    primary = preferred;
    lastError.clear();
    emit errorChanged();
    emit changed();
    return true;
}

QVariantMap MachineStore::find(const QString &id) const
{
    for (const auto &entry : rows)
        if (entry.toMap().value("id").toString() == id)
            return entry.toMap();
    return {};
}

bool MachineStore::replace(const QVariantMap &row)
{
    auto list = rows;
    for (auto &entry : list) {
        if (entry.toMap().value("id") == row.value("id")) {
            entry = row;
            return commit(list, primary);
        }
    }
    return false;
}

QString MachineStore::save(const QString &id, const QVariantMap &values)
{
    auto row = find(id);
    if (!id.isEmpty() && row.isEmpty())
        return {};
    const auto path = values.value("iso").toString();
    if (!row.contains("diskDir") && (!QFileInfo(path).isFile() || !QFileInfo(path).isReadable())) {
        fail(QCoreApplication::translate("Emulator", "Choose a readable ISO file."));
        return {};
    }
    const auto name = values.value("name").toString().simplified();
    for (const auto &item : std::as_const(rows)) {
        const auto other = item.toMap();
        if (other["id"] != id && !name.compare(other["name"].toString(), Qt::CaseInsensitive)) {
            fail(QCoreApplication::translate("Emulator", "An instance with this name already exists."));
            return {};
        }
    }
    row["name"] = name;
    row["iso"] = path;
    row["installed"] = values.value("installed").toBool() && path == systemImage;
    if (!row["installed"].toBool())
        row["edition"] = QFileInfo(path).fileName();
    else if (id.isEmpty() || !row.contains("edition"))
        row["edition"] = systemEdition;
    if (!values.value("edition").toString().isEmpty()) row["edition"] = values.value("edition");
    row["edition"] = imageName(path,row["edition"].toString());
    auto devices = values;
    migrateDevices(devices);
    for (const auto &key : hardware)
        if (devices.contains(key)) row[key] = devices[key];
    QStringList paths;
    for (const auto &folder : row.value("folders").toList()) {
        auto path = QFileInfo(folder.toMap().value("path").toString()).canonicalFilePath();
        if (path.isEmpty()) continue;
        if (path=="/") {
            fail(QCoreApplication::translate("Emulator","Choose a subfolder to share."));
            return {};
        }
        for (const auto &other : paths)
            if (path==other || path.startsWith(other+"/") || other.startsWith(path+"/")) {
                fail(QCoreApplication::translate("Emulator","Choose separate folders that do not contain one another."));
                return {};
            }
        paths << path;
    }
    if (!row.contains("internet")) row["internet"] = true;
    if (!valid(row) || name.size() > 60 || row["cores"].toInt() > maxCores() || row["memory"].toInt() > maxMemory()) {
        fail(QCoreApplication::translate("Emulator", "Enter a name and check the memory, cores and screen size."));
        return {};
    }
    if (!id.isEmpty())
        return replace(row) ? id : QString();
    const auto newId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    row["id"] = newId;
    row["keys"] = QVariantList{};
    row["snapshots"] = QVariantList{};
    auto list = rows;
    list.append(row);
    return commit(list, primary.isEmpty() ? newId : primary) ? newId : QString();
}

bool MachineStore::setDefault(const QString &id)
{
    return !find(id).isEmpty() && commit(rows, id);
}

bool MachineStore::remove(const QString &id)
{
    if (id == target)
        return fail(QCoreApplication::translate("Emulator", "Wait for installation to finish before deleting this instance."));
    auto list = rows;
    for (int i = 0; i < list.size(); ++i) {
        if (list[i].toMap()["id"] == id) {
            const auto disk = dir + "/vms/" + id;
            list.removeAt(i);
            if (!commit(list, id == primary ? list.value(0).toMap()["id"].toString() : primary))
                return false;
            if (QDir(disk).exists() && !QDir(disk).removeRecursively()) {
                fail(QCoreApplication::translate("Emulator", "The instance was deleted, but its disk could not be removed from ") + disk);
            }
            return true;
        }
    }
    return false;
}

void MachineStore::grantUsb(const QString &id)
{
    // Obtain a fresh device node from sysfs. Never accept an arbitrary path from a profile.
    for (const auto &item : Host::devices("usb") + Host::devices("camera")) {
        auto device=item.toMap();
        if (device["id"].toString()!=id) continue;
        if (device["access"].toBool()) { emit usbChecked(true); return; }
        const auto node=device["node"].toString();
        if (!QFileInfo::exists(node) || !QFileInfo::exists("/usr/bin/setfacl")) break;
        auto *job=new QProcess(this);
        connect(job,&QProcess::finished,this,[this,job](int code,QProcess::ExitStatus status) {
            emit usbChecked(code==0 && status==QProcess::NormalExit);
            job->deleteLater();
        });
        connect(job,&QProcess::errorOccurred,this,[this,job](QProcess::ProcessError error) {
            if (error==QProcess::FailedToStart) { emit usbChecked(false); job->deleteLater(); }
        });
        job->start("/usr/bin/pkexec",{"/usr/bin/setfacl","-m","u:"+QString::number(getuid())+":rw",node});
        return;
    }
    emit usbChecked(false);
}

bool MachineStore::floating(const QString &id, bool value)
{
    auto row = find(id);
    if (row.isEmpty()) return false;
    row["floating"] = value;
    return replace(row);
}

bool MachineStore::saveControls(const QString &id, const QString &package, const QVariantList &keys)
{
    auto row = find(id);
    if (row.isEmpty() || !GuestDisplay::validPackage(package))
        return false;
    QSet<int> used;
    for (const auto &entry : keys) {
        const auto binding = entry.toMap();
        const auto key = binding.value("key").toInt();
        if (key <= 0 || used.contains(key) || binding.value("label").toString().isEmpty())
            return false;
        used.insert(key);
        for (auto axis : {"x", "y"}) {
            bool ok = false;
            const auto value = binding.value(axis).toDouble(&ok);
            if (!ok || !std::isfinite(value) || value < 0 || value > 1)
                return false;
        }
    }
    auto maps = row.value("appKeys").toMap();
    if (keys.isEmpty())
        maps.remove(package);
    else
        maps[package] = keys;
    row["appKeys"] = maps;
    return replace(row);
}

bool MachineStore::snapshot(const QString &id, const QString &label)
{
    auto row = find(id);
    if (row.isEmpty() || label.trimmed().isEmpty())
        return false;
    auto versions = row.take("snapshots").toList();
    const auto key = QUuid::createUuid().toString(QUuid::WithoutBraces);
    if (row.contains("diskDir")) {
        const auto error = VirtualDisk::snapshot(row["diskDir"].toString(), key, false);
        if (!error.isEmpty())
            return fail(error);
    }
    versions.prepend(QVariantMap{{"label", label.trimmed()}, {"settings", row}, {"key", key}});
    row["snapshots"] = versions;
    return replace(row);
}

bool MachineStore::restore(const QString &id, int index)
{
    auto row = find(id);
    const auto settings = row["snapshots"].toList().value(index).toMap()["settings"].toMap();
    if (!valid(settings))
        return false;
    if (settings.contains("diskDir")) {
        const auto key = row["snapshots"].toList().value(index).toMap()["key"].toString();
        if (!row.contains("diskDir") || QUuid(key).isNull())
            return fail(QCoreApplication::translate("Emulator", "This snapshot's disk is unavailable."));
        const auto error = VirtualDisk::snapshot(row["diskDir"].toString(), key, true);
        if (!error.isEmpty())
            return fail(error);
    }
    for (const auto &key : hardware + QStringList{"keys", "appKeys", "floating"}) {
        // A snapshot must never reinstate revoked host access.
        if (QStringList{"folders","usbs","mouse","mic","camera","clipboard"}.contains(key)) continue;
        row.remove(key);
        if (settings.contains(key)) row[key] = settings[key];
    }
    if (!row.contains("internet")) row["internet"] = true;
    return replace(row);
}

void MachineStore::readDisk(QVariantMap &row)
{
    const auto path = dir + "/vms/" + row["id"].toString();
    QFile size(path + "/size");
    if (row.contains("diskDir") || size.exists()) {
        row["diskDir"] = path;
        if (size.open(QIODevice::ReadOnly))
            row["size"] = size.readAll().toInt();
    }
}

void MachineStore::expandDisk(const QString &id, int gib)
{
    runDiskJob(id,gib,true);
}

void MachineStore::install(const QString &id, int gib)
{
    runDiskJob(id,gib,false);
}

void MachineStore::runDiskJob(const QString &id,int gib,bool grow)
{
    auto row = find(id);
    if (row.isEmpty() || !target.isEmpty() || row.contains("diskDir")!=grow)
        return;
    expanding=grow;
    target = id;
    stage = expanding ? QCoreApplication::translate("Emulator", "Expanding virtual disk…") : QCoreApplication::translate("Emulator", "Preparing installation…");
    emit progressChanged();
    const auto destination = dir + "/vms/" + id;
    job.setFuture(QtConcurrent::run([this, destination, row, gib] {
        auto progress=[this](const QString &step) {
            QMetaObject::invokeMethod(this, [this, step] {
                stage = step;
                emit progressChanged();
            });
        };
        if (row.contains("diskDir")) return VirtualDisk::expand(destination,gib,progress);
        return VirtualDisk::install(destination,row["iso"].toString(),gib,progress);
    }));
}

void MachineStore::download(const QString &edition)
{
    if (downloading() || (edition!="gapps" && edition!="foss")) return;
    variant = edition;
    transfer = QCoreApplication::translate("Emulator","Checking image…");
    fetch.start(dir+"/droid4linux-installer",{"image","--variant",edition});
    emit downloadChanged();
}
