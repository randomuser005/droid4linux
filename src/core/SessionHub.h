#pragma once
#include "VmManager.h"
#include <QHash>
#include <QGuiApplication>
#include <QKeySequence>

class SessionHub : public QObject {
    Q_OBJECT
    Q_PROPERTY(int running READ running NOTIFY changed)
public:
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
    void changed();
    void activate(bool direct);
private:
    QHash<QString, VmManager *> sessions;
};
