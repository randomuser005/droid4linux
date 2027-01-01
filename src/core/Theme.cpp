#include "Theme.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QStandardPaths>
#include <QStyleHints>
#include <algorithm>
#include <cmath>

namespace {
QColor mixColor(const QColor &a, const QColor &b, qreal ratio)
{
    const qreal t = qBound(0.0, ratio, 1.0);
    if (t <= 0)
        return a;
    if (t >= 1)
        return b;
    return QColor::fromRgbF(a.redF() * (1 - t) + b.redF() * t,
                            a.greenF() * (1 - t) + b.greenF() * t,
                            a.blueF() * (1 - t) + b.blueF() * t,
                            a.alphaF() * (1 - t) + b.alphaF() * t);
}

qreal luminance(const QColor &color)
{
    const auto channel = [](qreal value) {
        return value <= 0.03928 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * channel(color.redF()) + 0.7152 * channel(color.greenF())
        + 0.0722 * channel(color.blueF());
}

qreal contrast(const QColor &a, const QColor &b)
{
    const qreal first = luminance(a), second = luminance(b);
    return (std::max(first, second) + 0.05) / (std::min(first, second) + 0.05);
}

// Keeps a semantic color readable on a background by blending it toward the
// normal text color only as far as needed for a 4.5:1 contrast ratio.
QColor readable(QColor color, const QColor &background, const QColor &toward)
{
    color.setAlpha(255);
    if (contrast(color, background) >= 4.5)
        return color;
    for (int step = 1; step <= 20; ++step) {
        const QColor candidate = mixColor(color, toward, step * 0.05);
        if (contrast(candidate, background) >= 4.5)
            return candidate;
    }
    return contrast(toward, background) >= contrast(color, background) ? toward : color;
}

QColor parseColor(const QString &text)
{
    if (text.startsWith('#')) {
        const QColor color(text);
        return color.isValid() ? color : QColor();
    }
    const auto parts = text.split(',');
    if (parts.size() < 3 || parts.size() > 4)
        return {};
    int values[4] = {0, 0, 0, 255};
    for (int i = 0; i < parts.size(); ++i) {
        bool ok = false;
        values[i] = parts[i].trimmed().toInt(&ok);
        if (!ok || values[i] < 0 || values[i] > 255)
            return {};
    }
    return QColor(values[0], values[1], values[2], values[3]);
}

bool kdeEnvironment()
{
    const QByteArray desktop = qgetenv("XDG_CURRENT_DESKTOP").toUpper();
    const QByteArray platformTheme = qgetenv("QT_QPA_PLATFORMTHEME").toLower();
    return desktop.contains("KDE") || desktop.contains("PLASMA") || platformTheme.contains("kde");
}

bool isDefaultLightPalette(const QPalette &palette)
{
    const auto active = [&palette](QPalette::ColorRole role) {
        return palette.color(QPalette::Active, role);
    };
    return active(QPalette::Window) == QColor(0xef, 0xef, 0xef)
        && active(QPalette::Base) == QColor(Qt::white)
        && active(QPalette::Text) == QColor(Qt::black)
        && active(QPalette::Highlight) == QColor(0x30, 0x8c, 0xc6);
}

// Used only when the desktop reports a dark color scheme through Qt but the
// platform theme did not provide a matching palette (for example a bare portal
// integration). Real system palettes are always preferred.
QPalette fallbackDarkPalette()
{
    QPalette palette;
    const auto put = [&palette](QPalette::ColorRole role, const QColor &color) {
        palette.setColor(QPalette::Active, role, color);
        palette.setColor(QPalette::Inactive, role, color);
    };
    put(QPalette::Window, QColor("#1e2227"));
    put(QPalette::WindowText, QColor("#eef1f3"));
    put(QPalette::Base, QColor("#161a1e"));
    put(QPalette::AlternateBase, QColor("#1c2126"));
    put(QPalette::ToolTipBase, QColor("#2a3037"));
    put(QPalette::ToolTipText, QColor("#eef1f3"));
    put(QPalette::PlaceholderText, QColor("#8c97a1"));
    put(QPalette::Text, QColor("#eef1f3"));
    put(QPalette::Button, QColor("#262c33"));
    put(QPalette::ButtonText, QColor("#eef1f3"));
    put(QPalette::BrightText, QColor(Qt::white));
    put(QPalette::Light, QColor("#4a525b"));
    put(QPalette::Midlight, QColor("#3a424a"));
    put(QPalette::Dark, QColor("#15191d"));
    put(QPalette::Mid, QColor("#30373e"));
    put(QPalette::Shadow, QColor("#0b0d10"));
    put(QPalette::Highlight, QColor("#3daee9"));
    put(QPalette::HighlightedText, QColor(Qt::white));
    put(QPalette::Link, QColor("#3daee9"));
    put(QPalette::LinkVisited, QColor("#9b8bd6"));
    put(QPalette::Accent, QColor("#3daee9"));
    const auto disabled = [&palette](QPalette::ColorRole role, const QColor &color) {
        palette.setColor(QPalette::Disabled, role, color);
    };
    disabled(QPalette::Window, QColor("#1e2227"));
    disabled(QPalette::WindowText, QColor("#7c848c"));
    disabled(QPalette::Base, QColor("#161a1e"));
    disabled(QPalette::AlternateBase, QColor("#1c2126"));
    disabled(QPalette::Text, QColor("#7c848c"));
    disabled(QPalette::Button, QColor("#262c33"));
    disabled(QPalette::ButtonText, QColor("#7c848c"));
    disabled(QPalette::Highlight, QColor("#2d5568"));
    disabled(QPalette::HighlightedText, QColor("#aab2b9"));
    disabled(QPalette::ToolTipBase, QColor("#2a3037"));
    disabled(QPalette::ToolTipText, QColor("#7c848c"));
    disabled(QPalette::PlaceholderText, QColor("#6d7780"));
    disabled(QPalette::Link, QColor("#2d6a8a"));
    disabled(QPalette::LinkVisited, QColor("#5c5280"));
    disabled(QPalette::Accent, QColor("#2d5568"));
    return palette;
}
}

#include <QSettings>
QString Theme::mode() const { return QSettings().value("theme","auto").toString(); }
void Theme::setMode(const QString &value) {
    if (value==mode() || !QStringList{"auto","dark","light"}.contains(value)) return;
    QSettings().setValue("theme",value);
    refresh();
    emit modeChanged();
}

Theme::Theme(QObject *parent) : QObject(parent)
{
    m_sourcePalette = QGuiApplication::palette();
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(120);
    connect(&m_debounce, &QTimer::timeout, this, &Theme::refresh);
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this,
            [this](Qt::ColorScheme) { m_debounce.start(); });

    m_kde = kdeEnvironment();
    if (m_kde) {
        const QString path = kdeConfigPath();
        const QString directory = QFileInfo(path).absolutePath();
        if (QFileInfo(directory).isDir())
            m_watch.addPath(directory);
        if (QFileInfo::exists(path))
            m_watch.addPath(path);
        connect(&m_watch, &QFileSystemWatcher::fileChanged, this, [this](const QString &) {
            rewatchKde();
            m_debounce.start();
        });
        connect(&m_watch, &QFileSystemWatcher::directoryChanged, this, [this](const QString &) {
            rewatchKde();
            m_debounce.start();
        });
    }

    m_poll.setInterval(1000);
    connect(&m_poll, &QTimer::timeout, this, [this] {
        if (!m_applying && QGuiApplication::palette().cacheKey() != m_appliedKey)
            refresh();
    });
    refresh();
    m_poll.start();
}

QColor Theme::mix(const QColor &a, const QColor &b, qreal ratio) const
{
    return mixColor(a, b, ratio);
}

QHash<QString, QHash<QString, QColor>> Theme::parseKdeColors(const QByteArray &contents)
{
    QHash<QString, QHash<QString, QColor>> sections;
    QString section;
    const auto lines = QString::fromUtf8(contents).split('\n');
    for (const QString &rawLine : lines) {
        const QString line = rawLine.trimmed();
        if (line.isEmpty() || line.startsWith('#') || line.startsWith(';'))
            continue;
        if (line.startsWith('[') && line.endsWith(']')) {
            section = line.mid(1, line.size() - 2);
            continue;
        }
        const int equals = line.indexOf('=');
        if (equals <= 0 || section.isEmpty())
            continue;
        const QColor color = parseColor(line.mid(equals + 1).trimmed());
        if (color.isValid())
            sections[section][line.left(equals).trimmed()] = color;
    }
    return sections;
}

QString Theme::kdeConfigPath() const
{
    const QString config = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    const QString primary = config + "/kdeglobals";
    if (QFileInfo::exists(primary))
        return primary;
    return QDir::homePath() + "/.config/kdeglobals";
}

void Theme::rewatchKde()
{
    const QString path = kdeConfigPath();
    const QString directory = QFileInfo(path).absolutePath();
    if (QFileInfo(directory).isDir() && !m_watch.directories().contains(directory))
        m_watch.addPath(directory);
    if (QFileInfo::exists(path) && !m_watch.files().contains(path))
        m_watch.addPath(path);
}

void Theme::refresh()
{
    if (m_applying)
        return;
    const QPalette current = QGuiApplication::palette();
    // A different application palette means the platform theme updated it
    // (for example through the desktop portal). Our own setPalette() calls
    // are recognized by the applied cache key.
    if (m_initialized && current.cacheKey() != m_appliedKey && current != m_composed)
        m_sourcePalette = current;

    QHash<QString, QHash<QString, QColor>> sections;
    if (m_kde) {
        QFile file(kdeConfigPath());
        if (file.open(QIODevice::ReadOnly))
            sections = parseKdeColors(file.readAll());
    }
    const auto choice=mode();
    const bool loadedKde = choice=="auto" && !sections.isEmpty();
    const auto color = [&sections](const char *section, const char *key, QColor &target) {
        const auto foundSection = sections.constFind(QString::fromLatin1(section));
        if (foundSection == sections.constEnd())
            return false;
        const auto foundColor = foundSection->constFind(QString::fromLatin1(key));
        if (foundColor == foundSection->constEnd() || !foundColor->isValid())
            return false;
        target = *foundColor;
        return true;
    };
    const auto colors=choice=="dark" ? fallbackDarkPalette() :
        choice=="light" ? QPalette(QColor("#efefef")) : m_sourcePalette;
    const auto role = [&colors](QPalette::ColorRole r) {
        return colors.color(QPalette::Active, r);
    };

    QColor window = role(QPalette::Window);
    QColor windowText = role(QPalette::WindowText);
    QColor base = role(QPalette::Base);
    QColor alternateBase = role(QPalette::AlternateBase);
    QColor text = role(QPalette::Text);
    QColor button = role(QPalette::Button);
    QColor buttonText = role(QPalette::ButtonText);
    QColor highlight = role(QPalette::Highlight);
    QColor highlightedText = role(QPalette::HighlightedText);
    QColor toolTipBase = role(QPalette::ToolTipBase);
    QColor toolTipText = role(QPalette::ToolTipText);
    QColor placeholder = role(QPalette::PlaceholderText);
    QColor link = role(QPalette::Link);
    QColor linkVisited = role(QPalette::LinkVisited);
    QColor accent = role(QPalette::Accent);

    if (choice=="auto" && !loadedKde && QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark
        && isDefaultLightPalette(m_sourcePalette)) {
        const QPalette fallback = fallbackDarkPalette();
        window = fallback.color(QPalette::Window);
        windowText = fallback.color(QPalette::WindowText);
        base = fallback.color(QPalette::Base);
        alternateBase = fallback.color(QPalette::AlternateBase);
        text = fallback.color(QPalette::Text);
        button = fallback.color(QPalette::Button);
        buttonText = fallback.color(QPalette::ButtonText);
        toolTipBase = fallback.color(QPalette::ToolTipBase);
        toolTipText = fallback.color(QPalette::ToolTipText);
        placeholder = fallback.color(QPalette::PlaceholderText);
        link = fallback.color(QPalette::Link);
        linkVisited = fallback.color(QPalette::LinkVisited);
        highlight = fallback.color(QPalette::Highlight);
        highlightedText = fallback.color(QPalette::HighlightedText);
        accent = fallback.color(QPalette::Accent);
    }

    if (loadedKde) {
        color("Colors:Window", "BackgroundNormal", window);
        color("Colors:Window", "ForegroundNormal", windowText);
        color("Colors:View", "BackgroundNormal", base);
        color("Colors:View", "BackgroundAlternate", alternateBase);
        color("Colors:View", "ForegroundNormal", text);
        color("Colors:Button", "BackgroundNormal", button);
        color("Colors:Button", "ForegroundNormal", buttonText);
        color("Colors:Selection", "BackgroundNormal", highlight);
        color("Colors:Selection", "ForegroundNormal", highlightedText);
        color("Colors:Tooltip", "BackgroundNormal", toolTipBase);
        color("Colors:Tooltip", "ForegroundNormal", toolTipText);
        color("Colors:Window", "ForegroundLink", link);
        color("Colors:Window", "ForegroundVisited", linkVisited);
        if (!color("Colors:Window", "ForegroundInactive", placeholder))
            color("Colors:View", "ForegroundInactive", placeholder);
        // KDE treats the selection color as the accent unless an explicit
        // accent color is configured.
        accent = highlight;
        color("General", "AccentColor", accent);
    } else {
        accent = role(QPalette::Accent);
    }
    if (!accent.isValid() || accent.alpha() == 0)
        accent = highlight;

    const bool dark = luminance(window) < 0.5;
    QColor positive = dark ? QColor("#3dba7a") : QColor("#1b7f45");
    QColor negative = dark ? QColor("#f07178") : QColor("#c0353f");
    QColor neutral = dark ? QColor("#f5a623") : QColor("#a86400");
    if (loadedKde) {
        const auto semantic = [&color](const char *key, QColor &target) {
            for (const char *section : {"Colors:View", "Colors:Button", "Colors:Window"})
                color(section, key, target);
        };
        semantic("ForegroundPositive", positive);
        semantic("ForegroundNegative", negative);
        semantic("ForegroundNeutral", neutral);
    }

    const QColor border = mixColor(window, windowText, dark ? 0.24 : 0.19);
    const QColor borderSoft = mixColor(window, windowText, dark ? 0.13 : 0.10);
    const QColor lightRole = mixColor(window, windowText, dark ? 0.10 : 0.08);
    const QColor midlightRole = mixColor(window, windowText, dark ? 0.15 : 0.12);
    const QColor darkRole = mixColor(window, windowText, dark ? 0.34 : 0.28);
    const QColor shadowRole(0, 0, 0);
    const QColor brightText = luminance(highlight) < 0.5 ? QColor(Qt::white) : QColor(Qt::black);

    QPalette composed;
    const auto put = [&composed](QPalette::ColorRole r, const QColor &c) {
        composed.setColor(QPalette::Active, r, c);
        composed.setColor(QPalette::Inactive, r, c);
    };
    put(QPalette::Window, window);
    put(QPalette::WindowText, windowText);
    put(QPalette::Base, base);
    put(QPalette::AlternateBase, alternateBase);
    put(QPalette::Text, text);
    put(QPalette::Button, button);
    put(QPalette::ButtonText, buttonText);
    put(QPalette::BrightText, brightText);
    put(QPalette::Highlight, highlight);
    put(QPalette::HighlightedText, highlightedText);
    put(QPalette::ToolTipBase, toolTipBase);
    put(QPalette::ToolTipText, toolTipText);
    put(QPalette::PlaceholderText, placeholder);
    put(QPalette::Link, link);
    put(QPalette::LinkVisited, linkVisited);
    put(QPalette::Accent, accent);
    put(QPalette::Light, lightRole);
    put(QPalette::Midlight, midlightRole);
    put(QPalette::Dark, darkRole);
    put(QPalette::Mid, border);
    put(QPalette::Shadow, shadowRole);

    const auto disabled = [&composed](QPalette::ColorRole r, const QColor &c) {
        composed.setColor(QPalette::Disabled, r, c);
    };
    const QColor disabledHighlight = mixColor(highlight, window, 0.5);
    disabled(QPalette::Window, window);
    disabled(QPalette::WindowText, mixColor(windowText, window, 0.5));
    disabled(QPalette::Base, base);
    disabled(QPalette::AlternateBase, alternateBase);
    disabled(QPalette::Text, mixColor(text, base, 0.5));
    disabled(QPalette::Button, button);
    disabled(QPalette::ButtonText, mixColor(buttonText, button, 0.5));
    disabled(QPalette::BrightText, brightText);
    disabled(QPalette::Highlight, disabledHighlight);
    disabled(QPalette::HighlightedText, mixColor(highlightedText, disabledHighlight, 0.5));
    disabled(QPalette::ToolTipBase, toolTipBase);
    disabled(QPalette::ToolTipText, mixColor(toolTipText, toolTipBase, 0.5));
    disabled(QPalette::PlaceholderText, mixColor(placeholder, window, 0.4));
    disabled(QPalette::Link, mixColor(link, window, 0.5));
    disabled(QPalette::LinkVisited, mixColor(linkVisited, window, 0.5));
    disabled(QPalette::Accent, mixColor(accent, window, 0.5));
    disabled(QPalette::Light, lightRole);
    disabled(QPalette::Midlight, midlightRole);
    disabled(QPalette::Dark, darkRole);
    disabled(QPalette::Mid, border);
    disabled(QPalette::Shadow, shadowRole);

    if (m_initialized && composed == m_composed) {
        if (current.cacheKey() != m_appliedKey) {
            m_applying = true;
            if (current != composed)
                QGuiApplication::setPalette(composed);
            m_applying = false;
            m_appliedKey = QGuiApplication::palette().cacheKey();
        }
        return;
    }
    m_composed = composed;
    m_initialized = true;

    m_window = window;
    m_windowText = windowText;
    m_base = base;
    m_alternateBase = alternateBase;
    m_toolTipBase = toolTipBase;
    m_toolTipText = toolTipText;
    m_placeholderText = placeholder;
    m_text = text;
    m_button = button;
    m_buttonText = buttonText;
    m_brightText = brightText;
    m_light = lightRole;
    m_midlight = midlightRole;
    m_dark = darkRole;
    m_mid = border;
    m_shadow = shadowRole;
    m_highlight = highlight;
    m_highlightedText = highlightedText;
    m_link = link;
    m_linkVisited = linkVisited;
    m_accent = accent;
    m_darkMode = dark;

    m_panel = mixColor(window, windowText, dark ? 0.09 : 0.055);
    m_sidebar = mixColor(window, windowText, dark ? 0.05 : 0.028);
    m_surface = mixColor(window, windowText, dark ? 0.04 : 0.015);
    m_preview = mixColor(base, window, dark ? 0.35 : 0.55);
    m_video = mixColor(QColor(12, 15, 18), window, dark ? 0.35 : 0.02);
    m_border = border;
    m_borderSoft = borderSoft;
    m_subtleText = readable(mixColor(windowText, window, dark ? 0.35 : 0.38), window, windowText);
    m_badge = mixColor(m_panel, windowText, dark ? 0.10 : 0.07);
    m_accentText = readable(accent, window, windowText);
    const QColor onAccentWhite(Qt::white), onAccentBlack(Qt::black);
    const QColor onAccentFallback = contrast(onAccentWhite, accent) >= contrast(onAccentBlack, accent)
        ? onAccentWhite : onAccentBlack;
    m_onAccent = contrast(highlightedText, accent) >= 4.5 ? highlightedText : onAccentFallback;
    m_selection = mixColor(base, accent, dark ? 0.28 : 0.20);
    m_selectionBorder = mixColor(accent, window, dark ? 0.15 : 0.30);
    m_rowHover = mixColor(m_sidebar, accent, dark ? 0.18 : 0.10);
    m_hover = mixColor(button, accent, dark ? 0.24 : 0.12);
    m_pressed = mixColor(button, accent, dark ? 0.38 : 0.22);
    m_primary = mixColor(button, accent, dark ? 0.32 : 0.18);
    m_primaryHover = mixColor(button, accent, dark ? 0.42 : 0.26);
    m_primaryPressed = mixColor(button, accent, dark ? 0.52 : 0.34);
    m_primaryBorder = mixColor(accent, m_primary, dark ? 0.20 : 0.35);
    m_primaryText = readable(accent, m_primary, windowText);
    m_positive = positive;
    m_positiveBg = mixColor(window, positive, dark ? 0.22 : 0.14);
    m_positiveText = readable(positive, m_positiveBg, windowText);
    m_negative = negative;
    m_negativeBg = mixColor(window, negative, dark ? 0.22 : 0.14);
    m_negativeText = readable(negative, m_negativeBg, windowText);
    m_neutral = neutral;

    m_applying = true;
    if (QGuiApplication::palette() != composed)
        QGuiApplication::setPalette(composed);
    m_applying = false;
    m_appliedKey = QGuiApplication::palette().cacheKey();
    emit changed();
}
