#pragma once
#include "VmManager.h"
#include <QHash>
#include <QFileDialog>
#include <QWindow>
#include <QGuiApplication>
#include <QKeySequence>
#include <QSettings>

class SessionHub : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY languageChanged)
    Q_PROPERTY(int running READ running NOTIFY changed)
public:
    QString language() const { return QSettings().value("language","auto").toString(); }
    void setLanguage(const QString &lang) {
        if (lang == language() || !QStringList{"en","pt","auto"}.contains(lang)) return;
        QSettings().setValue("language", lang);
        emit languageChanged();
    }
    int running() const {
        int n = 0;
        for (auto vm : sessions)
            n += vm->busy();
        return n;
    }
    Q_INVOKABLE QObject *session(const QString &id) {
        if (!sessions.contains(id)) {
            auto vm = new VmManager;
            vm->setParent(this);
            sessions[id] = vm;
            connect(vm, &VmManager::changed, this, &SessionHub::changed);
        }
        return sessions[id];
    }
    Q_INVOKABLE QUrl pickFile(const QString &title, const QString &filter) {
        auto *parent = QGuiApplication::focusWindow();
        QFileDialog dialog;
        dialog.setOption(QFileDialog::DontUseNativeDialog);
        dialog.setWindowTitle(title);
        dialog.setPalette(QGuiApplication::palette());
        dialog.setFileMode(filter.isEmpty() ? QFileDialog::Directory : QFileDialog::ExistingFile);
        if (!filter.isEmpty()) dialog.setNameFilter(filter);
        else dialog.setOption(QFileDialog::ShowDirsOnly);
        dialog.winId();
        dialog.windowHandle()->setTransientParent(parent);
        if (dialog.exec()!=QDialog::Accepted) return {};
        return dialog.selectedUrls().value(0);
    }
    Q_INVOKABLE QString keyName(int key) const {
        return QKeySequence(key).toString(QKeySequence::NativeText);
    }
    Q_INVOKABLE void exitApp() { QCoreApplication::exit(0); }
    Q_INVOKABLE void forget(const QString &id) {
        if (auto *vm = sessions.take(id)) {
            vm->stop();
            vm->deleteLater();
            emit changed();
        }
    }
    Q_INVOKABLE void stopAll() {
        for (auto vm : sessions)
            vm->stop();
    }
signals:
    void languageChanged();
    void changed();
    void activate(bool direct);
private:
    QHash<QString, VmManager *> sessions;
};
