#pragma once
#include <QString>
#include <functional>

namespace VirtualDisk {
QString install(const QString &destination, const QString &iso, int gib,
                const std::function<void(QString)> &progress);
QString expand(const QString &folder, int gib, const std::function<void(QString)> &progress);
QString snapshot(const QString &folder, const QString &key, bool restore);
}
