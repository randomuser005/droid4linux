#pragma once
#include <QFile>
#include <QThread>
#include <QVariantList>
#include <QVariantMap>
#include <unistd.h>

namespace Host
{
inline int cores()
{
    return qBound(1, QThread::idealThreadCount(), 16);
}
inline int memory()
{
    return int(
        qBound<qint64>(0LL, qint64(sysconf(_SC_PHYS_PAGES)) * sysconf(_SC_PAGESIZE) / (1LL << 30), 16LL));
}
inline const QStringList resolutions{"1280x720", "1600x900", "1920x1080", "720x1280", "900x1600", "1080x1920", "1366x768", "2560x1440", "3840x2160"};
QVariantList devices(const QString &type);
bool has(const QString &type, const QString &device);
} // namespace Host
