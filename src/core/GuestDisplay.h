#pragma once
#include <QRegularExpression>
#include <QSize>

namespace GuestDisplay {
inline bool validPackage(const QString &name)
{
    static const QRegularExpression package(R"(^[a-zA-Z][a-zA-Z0-9_]*(?:\.[a-zA-Z][a-zA-Z0-9_]*)*\z)");
    return name.size() <= 255 && package.match(name).hasMatch();
}

// Older Android releases may not expose the focused task through the touch service.
inline QString resumedPackage(const QByteArray &dump)
{
    static const QRegularExpression activity(
        R"((?:topResumedActivity|mResumedActivity|ResumedActivity|mFocusedApp)\s*[:=]\s*ActivityRecord\{[^\n]*?\bu\d+\s+([\w.]+)/)");
    return activity.match(QString::fromUtf8(dump)).captured(1);
}

// 0 follows the viewport, 1 locks portrait and 2 locks landscape.
inline QSize fit(QSize viewport, int orientation)
{
    if (orientation && (viewport.width() < viewport.height()) != (orientation == 1))
        viewport.transpose();
    // Limit the render target and keep even dimensions for the Android compositor.
    if (viewport.width() > 3840 || viewport.height() > 3840)
        viewport.scale(3840, 3840, Qt::KeepAspectRatio);
    return {qMax(320, viewport.width() & ~1), qMax(320, viewport.height() & ~1)};
}
}
