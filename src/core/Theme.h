#pragma once

#include <QColor>
#include <QFileSystemWatcher>
#include <QHash>
#include <QObject>
#include <QPalette>
#include <QTimer>

// Exposes the desktop color scheme (light, dark and any custom colors) to QML.
// The palette comes from Qt's platform theme and, on KDE, is refreshed live
// from kdeglobals because the KDE platform theme does not watch that file.
class Theme : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString mode READ mode WRITE setMode NOTIFY modeChanged)
    Q_PROPERTY(QColor window MEMBER m_window NOTIFY changed)
    Q_PROPERTY(QColor windowText MEMBER m_windowText NOTIFY changed)
    Q_PROPERTY(QColor base MEMBER m_base NOTIFY changed)
    Q_PROPERTY(QColor alternateBase MEMBER m_alternateBase NOTIFY changed)
    Q_PROPERTY(QColor toolTipBase MEMBER m_toolTipBase NOTIFY changed)
    Q_PROPERTY(QColor toolTipText MEMBER m_toolTipText NOTIFY changed)
    Q_PROPERTY(QColor placeholderText MEMBER m_placeholderText NOTIFY changed)
    Q_PROPERTY(QColor text MEMBER m_text NOTIFY changed)
    Q_PROPERTY(QColor button MEMBER m_button NOTIFY changed)
    Q_PROPERTY(QColor buttonText MEMBER m_buttonText NOTIFY changed)
    Q_PROPERTY(QColor brightText MEMBER m_brightText NOTIFY changed)
    Q_PROPERTY(QColor light MEMBER m_light NOTIFY changed)
    Q_PROPERTY(QColor midlight MEMBER m_midlight NOTIFY changed)
    Q_PROPERTY(QColor dark MEMBER m_dark NOTIFY changed)
    Q_PROPERTY(QColor mid MEMBER m_mid NOTIFY changed)
    Q_PROPERTY(QColor shadow MEMBER m_shadow NOTIFY changed)
    Q_PROPERTY(QColor highlight MEMBER m_highlight NOTIFY changed)
    Q_PROPERTY(QColor highlightedText MEMBER m_highlightedText NOTIFY changed)
    Q_PROPERTY(QColor link MEMBER m_link NOTIFY changed)
    Q_PROPERTY(QColor linkVisited MEMBER m_linkVisited NOTIFY changed)
    Q_PROPERTY(QColor accent MEMBER m_accent NOTIFY changed)
    Q_PROPERTY(bool darkMode MEMBER m_darkMode NOTIFY changed)
    // Colors derived from the system palette for the application surfaces
    Q_PROPERTY(QColor panel MEMBER m_panel NOTIFY changed)
    Q_PROPERTY(QColor sidebar MEMBER m_sidebar NOTIFY changed)
    Q_PROPERTY(QColor surface MEMBER m_surface NOTIFY changed)
    Q_PROPERTY(QColor preview MEMBER m_preview NOTIFY changed)
    Q_PROPERTY(QColor video MEMBER m_video NOTIFY changed)
    Q_PROPERTY(QColor border MEMBER m_border NOTIFY changed)
    Q_PROPERTY(QColor borderSoft MEMBER m_borderSoft NOTIFY changed)
    Q_PROPERTY(QColor subtleText MEMBER m_subtleText NOTIFY changed)
    Q_PROPERTY(QColor badge MEMBER m_badge NOTIFY changed)
    Q_PROPERTY(QColor accentText MEMBER m_accentText NOTIFY changed)
    Q_PROPERTY(QColor onAccent MEMBER m_onAccent NOTIFY changed)
    Q_PROPERTY(QColor selection MEMBER m_selection NOTIFY changed)
    Q_PROPERTY(QColor selectionBorder MEMBER m_selectionBorder NOTIFY changed)
    Q_PROPERTY(QColor hover MEMBER m_hover NOTIFY changed)
    Q_PROPERTY(QColor pressed MEMBER m_pressed NOTIFY changed)
    Q_PROPERTY(QColor rowHover MEMBER m_rowHover NOTIFY changed)
    Q_PROPERTY(QColor primary MEMBER m_primary NOTIFY changed)
    Q_PROPERTY(QColor primaryHover MEMBER m_primaryHover NOTIFY changed)
    Q_PROPERTY(QColor primaryPressed MEMBER m_primaryPressed NOTIFY changed)
    Q_PROPERTY(QColor primaryBorder MEMBER m_primaryBorder NOTIFY changed)
    Q_PROPERTY(QColor primaryText MEMBER m_primaryText NOTIFY changed)
    Q_PROPERTY(QColor positive MEMBER m_positive NOTIFY changed)
    Q_PROPERTY(QColor positiveText MEMBER m_positiveText NOTIFY changed)
    Q_PROPERTY(QColor positiveBg MEMBER m_positiveBg NOTIFY changed)
    Q_PROPERTY(QColor negative MEMBER m_negative NOTIFY changed)
    Q_PROPERTY(QColor negativeText MEMBER m_negativeText NOTIFY changed)
    Q_PROPERTY(QColor negativeBg MEMBER m_negativeBg NOTIFY changed)
    Q_PROPERTY(QColor neutral MEMBER m_neutral NOTIFY changed)
public:
    QString mode() const;
    void setMode(const QString &value);
    explicit Theme(QObject *parent = nullptr);
    Q_INVOKABLE QColor mix(const QColor &a, const QColor &b, qreal ratio) const;
    static QHash<QString, QHash<QString, QColor>> parseKdeColors(const QByteArray &contents);
signals:
    void modeChanged();
    void changed();
private:
    void refresh();
    void rewatchKde();
    QString kdeConfigPath() const;

    QPalette m_sourcePalette;
    QPalette m_composed;
    qint64 m_appliedKey = 0;
    bool m_initialized = false;
    bool m_applying = false;
    bool m_kde = false;
    QFileSystemWatcher m_watch;
    QTimer m_debounce;
    QTimer m_poll;

    QColor m_window, m_windowText, m_base, m_alternateBase, m_toolTipBase, m_toolTipText,
        m_placeholderText, m_text, m_button, m_buttonText, m_brightText, m_light, m_midlight,
        m_dark, m_mid, m_shadow, m_highlight, m_highlightedText, m_link, m_linkVisited, m_accent;
    bool m_darkMode = false;
    QColor m_panel, m_sidebar, m_surface, m_preview, m_video, m_border, m_borderSoft,
        m_subtleText, m_badge, m_accentText, m_onAccent, m_selection, m_selectionBorder,
        m_hover, m_pressed, m_rowHover, m_primary, m_primaryHover, m_primaryPressed,
        m_primaryBorder, m_primaryText, m_positive, m_positiveText, m_positiveBg,
        m_negative, m_negativeText, m_negativeBg, m_neutral;
};
