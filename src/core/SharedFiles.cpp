#include "SharedFiles.h"
#include <QCryptographicHash>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <dirent.h>
#include <fcntl.h>
#include <linux/fs.h>
#include <memory>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>

namespace
{
QByteArray child(const QByteArray &parent, const QByteArray &name)
{
    return (parent + '\0' + name);
}
QString docId(const QByteArray &raw)
{
    return QString::fromLatin1(raw.toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals));
}
QJsonObject entry(const QByteArray &id, const QString &name, const struct stat &st, bool writable,
                  bool top = false)
{
    return {{"id", docId(id)},
            {"name", name},
            {"dir", bool(S_ISDIR(st.st_mode))},
            {"write", writable && (S_ISDIR(st.st_mode) || st.st_nlink == 1)},
            {"top", top},
            {"size", qint64(st.st_size)},
            {"mtime", qint64(st.st_mtime) * 1000}};
}
} // namespace
SharedFiles::SharedFiles(const QVariantList &folders)
{
    QSet<QString> names;
    for (const auto &item : folders) {
        auto folder = item.toMap()["path"].toString();
        const QFileInfo info(folder);
        if (!info.isAbsolute() || info.isSymLink() || !info.isDir() || info.canonicalFilePath() == "/")
            continue;
        int fd = ::open(QFile::encodeName(folder).constData(), O_CLOEXEC | O_RDONLY | O_DIRECTORY | O_NOFOLLOW);
        if (fd < 0)
            continue;
        auto token =
            QCryptographicHash::hash(info.canonicalFilePath().toUtf8(), QCryptographicHash::Sha256).toHex();
        auto name = info.fileName();
        for (int i = 2; names.contains(name); ++i)
            name = info.fileName() + " (" + QString::number(i) + ")";
        names.insert(name);
        roots.append({fd, token, name, item.toMap()["write"].toBool()});
    }
}
SharedFiles::~SharedFiles()
{
    for (const auto &root : roots)
        ::close(root.fd);
}
QByteArray SharedFiles::reply(const QByteArray &line) const
{
    auto args = line.trimmed().split(' ');
    if (args.size() != 4 || args[1].size() > 6000)
        return {};
    QJsonArray result;
    struct stat st{};
    if (args[0] == "list" && args[1] == "root") {
        for (const auto &r : roots)
            if (!::fstat(r.fd, &st))
                result.append(entry(r.token, r.name, st, r.writable, true));
        return QJsonDocument(result).toJson(QJsonDocument::Compact);
    }
    auto raw = QByteArray::fromBase64(args[1],
                                      QByteArray::Base64UrlEncoding | QByteArray::AbortOnBase64DecodingErrors);
    auto parts = raw.split('\0');
    int fd = -1;
    QString name;
    bool writable = false;
    for (const auto &r : roots)
        if (parts.first() == r.token) {
            fd = ::openat(r.fd, ".", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
            name = r.name;
            writable = r.writable;
            break;
        }
    if (fd < 0)
        return {};
    const auto op = args[0];
    const bool mutation = op == "write" || op == "truncate" || op == "rename" || op == "delete" ||
                          op == "create" || op == "mkdir";
    if (mutation && !writable) {
        ::close(fd);
        return {};
    }
    const auto validName = [](const QByteArray &s) {
        return !s.isEmpty() && s.size() <= 255 && s != "." && s != ".." && !s.contains('/') &&
               !s.contains('\0');
    };
    auto newName = QByteArray::fromBase64(args[3], QByteArray::Base64UrlEncoding |
                                                       QByteArray::AbortOnBase64DecodingErrors);
    if ((op == "rename" || op == "create" || op == "mkdir") && !validName(newName)) {
        ::close(fd);
        return {};
    }
    for (int i = 1; i < parts.size(); ++i) {
        const auto &part = parts[i];
        int next = -1;
        if (validName(part) && !::fstatat(fd, part.constData(), &st, AT_SYMLINK_NOFOLLOW) &&
            (S_ISREG(st.st_mode) || S_ISDIR(st.st_mode))) {
            const bool leaf = i == parts.size() - 1;
            if (leaf && (op == "delete" || op == "rename")) {
                const bool ok = op == "delete"
                                    ? !::unlinkat(fd, part.constData(), S_ISDIR(st.st_mode) ? AT_REMOVEDIR : 0)
                                    : !::syscall(SYS_renameat2, fd, part.constData(), fd, newName.constData(),
                                                 RENAME_NOREPLACE);
                ::close(fd);
                if (!ok)
                    return {};
                return op == "delete" ? QByteArray("ok")
                                      : docId(child(raw.left(raw.lastIndexOf('\0')), newName)).toLatin1();
            }
            int access = leaf && (op == "write" || op == "truncate") ? O_WRONLY : O_RDONLY;
            next = ::openat(fd, part.constData(), access | O_NONBLOCK | O_NOFOLLOW | O_CLOEXEC);
        }
        ::close(fd);
        if (next < 0)
            return {};
        fd = next;
        name = QFile::decodeName(part);
    }
    if (::fstat(fd, &st)) {
        ::close(fd);
        return {};
    }
    if (S_ISDIR(st.st_mode)) {
        if (op == "mkdir" || op == "create") {
            bool ok = false;
            if (op == "mkdir")
                ok = !::mkdirat(fd, newName.constData(), 0700);
            else {
                auto created = ::openat(fd, newName.constData(),
                                        O_WRONLY | O_NOFOLLOW | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
                if (created >= 0) {
                    ::close(created);
                    ok = true;
                }
            }
            ::close(fd);
            return ok ? docId(child(raw, newName)).toLatin1() : QByteArray();
        }
        if (op != "stat" && op != "list") {
            ::close(fd);
            return {};
        }
        auto *dir = ::fdopendir(fd);
        if (!dir) {
            ::close(fd);
            return {};
        }
        if (args[0] == "stat") {
            ::closedir(dir);
            return QJsonDocument(entry(raw, name, st, writable, parts.size() == 1))
                .toJson(QJsonDocument::Compact);
        }
        if (args[0] == "list") {
            while (auto *item = ::readdir(dir)) {
                QByteArray part(item->d_name);
                if (part == "." || part == ".." || ::fstatat(fd, item->d_name, &st, AT_SYMLINK_NOFOLLOW) ||
                    !(S_ISDIR(st.st_mode) || S_ISREG(st.st_mode)))
                    continue;
                result.append(entry(child(raw, part), QFile::decodeName(part), st, writable));
                if (result.size() >= 4096)
                    break;
            }
        }
        ::closedir(dir);
        return QJsonDocument(result).toJson(QJsonDocument::Compact);
    }
    if (op == "write" || op == "truncate") {
        bool validOffset = false;
        qint64 offset = args[2].toLongLong(&validOffset);
        bool ok = validOffset && offset >= 0 && offset <= st.st_size && st.st_nlink == 1 && S_ISREG(st.st_mode);
        if (ok && op == "truncate")
            ok = !::ftruncate(fd, 0);
        if (ok && op == "write")
            ok = !newName.isEmpty() && newName.size() <= 262144 &&
                 ::pwrite(fd, newName.constData(), newName.size(), offset) == newName.size();
        ::close(fd);
        return ok ? QByteArray("ok") : QByteArray();
    }
    QFile file;
    if (!S_ISREG(st.st_mode) || !file.open(fd, QIODevice::ReadOnly, QFileDevice::AutoCloseHandle)) {
        ::close(fd);
        return {};
    }
    if (args[0] == "stat")
        return QJsonDocument(entry(raw, name, st, writable, parts.size() == 1)).toJson(QJsonDocument::Compact);
    bool ok1 = false, ok2 = false;
    auto offset = args[2].toLongLong(&ok1);
    int count = args[3].toInt(&ok2);
    if (args[0] != "read" || !ok1 || !ok2 || offset < 0 || count <= 0 || count > 262144 || !file.seek(offset))
        return {};
    return offset >= st.st_size ? QByteArray("") : file.read(count);
}
