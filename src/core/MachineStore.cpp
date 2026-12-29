#include <QCoreApplication>
#include "MachineStore.h"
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

bool valid(const QVariantMap &m)
{
    const int ram = m.value("memory").toInt(), cores = m.value("cores").toInt();
    return !m.value("name").toString().trimmed().isEmpty()
        && ram >= 2 && ram <= 16 && cores >= 2 && cores <= 16
        && QStringList{"1280x720", "1600x900", "1920x1080"}.contains(m.value("resolution").toString());
}
}

MachineStore::MachineStore(const QString &directory) : dir(directory)
{
    connect(&job, &QFutureWatcherBase::finished, this, [this] {
        const auto id = target;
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
        if (replace(row))
            emit installed(id);
    });
    const auto setup = readObject(dir + "/installation.json");
    systemImage = setup.value("iso").toString();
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
        const auto source = setup.value("source").toString();
        save("", {{"name", source == "local" ? QCoreApplication::translate("Emulator", "My Android") : "Android 13"},
                  {"iso", systemImage}, {"installed", true},
                  {"memory", setup.value("memory", 4)}, {"cores", setup.value("cores", 4)},
                  {"venus", setup.value("venus")}, {"separate", setup.value("separate")},
                  {"resolution", "1280x720"}});
    }
    // Only profiles linked to the installer follow a replacement of its image.
    for (auto &item : rows) {
        auto row = item.toMap();
        if (row.value("internet").isNull())
            row["internet"] = true;
        readDisk(row);
        item = row;
        if (!row.contains("diskDir") && row.value("installed").toBool() && !systemImage.isEmpty()) {
            row["iso"] = systemImage;
            const auto source = setup.value("source").toString();
            row["edition"] = source == "gapps" ? "Bliss OS 16.9.7 · Google Play"
                           : source == "foss" ? "Bliss OS 16.9.7 · FOSS" : QCoreApplication::translate("Emulator", "Local image");
            item = row;
        }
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
    else if (id.isEmpty())
        row["edition"] = "Bliss OS";
    for (const auto key : {"memory", "cores", "resolution", "venus", "separate", "internet"})
        row[key] = values.value(key, key == QString("internet"));
    if (!valid(row) || name.size() > 60) {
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

bool MachineStore::mapKey(const QString &id, int key, const QString &label, double x, double y)
{
    auto row = find(id);
    if (row.isEmpty() || key <= 0 || !std::isfinite(x) || !std::isfinite(y))
        return false;
    auto keys = row["keys"].toList();
    for (int i = keys.size() - 1; i >= 0; --i)
        if (keys[i].toMap()["key"].toInt() == key)
            keys.removeAt(i);
    if (!label.isEmpty()) {
        if (x < 0 || y < 0 || x > 1 || y > 1)
            return false;
        keys.append(QVariantMap{{"key", key}, {"label", label}, {"x", x}, {"y", y}});
    }
    row["keys"] = keys;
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
    for (const auto key : {"memory", "cores", "resolution", "venus", "separate", "internet", "keys"})
        row[key] = settings.value(key, key == QString("internet"));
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

void MachineStore::install(const QString &id, int gib)
{
    auto row = find(id);
    if (row.isEmpty() || !target.isEmpty() || row.contains("diskDir"))
        return;
    target = id;
    stage = QCoreApplication::translate("Emulator", "Preparing installation…");
    emit progressChanged();
    const auto destination = dir + "/vms/" + id;
    job.setFuture(QtConcurrent::run([this, destination, row, gib] {
        return VirtualDisk::install(destination, row["iso"].toString(), gib, [this](const QString &step) {
            QMetaObject::invokeMethod(this, [this, step] {
                stage = step;
                emit progressChanged();
            });
        });
    }));
}
