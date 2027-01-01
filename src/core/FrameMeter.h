#pragma once
#include <QByteArray>
#include <QtMath>

namespace FrameMeter
{
inline qint64 total(const QByteArray &dump)
{
    constexpr char marker[] = "Total frames count:";
    const auto pos = dump.indexOf(marker);
    if (pos < 0)
        return -1;
    bool ok = false;
    const auto number = dump.mid(pos + sizeof(marker) - 1).split('\n').first().trimmed().toLongLong(&ok);
    return ok && number >= 0 ? number : -1;
}
inline int rate(qint64 previous, qint64 current, qint64 elapsedMs)
{
    if (previous < 0 || current < previous || elapsedMs <= 0 || elapsedMs > 5000)
        return -1;
    const auto value = 1000. * (current - previous) / elapsedMs;
    return value > 1000 ? -1 : qRound(value);
}
} // namespace FrameMeter
