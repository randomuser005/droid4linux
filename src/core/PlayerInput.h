#pragma once

#include "QmpClient.h"
#include <QPointer>
#include <QWindow>

// Own input for just one player. The SDL child is a display surface only.
class PlayerInput final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool captured READ captured NOTIFY captureChanged)
    Q_PROPERTY(bool enabled MEMBER enabled WRITE setEnabled NOTIFY enabledChanged)
public:
    explicit PlayerInput(QmpClient &client) : qmp(client) {}
    ~PlayerInput() override { release(); }
    bool captured() const { return grabbing; }
    Q_INVOKABLE void bind(QWindow *window);
    Q_INVOKABLE bool grab();
    Q_INVOKABLE void release();
    Q_INVOKABLE void key(int scan, bool down);
    Q_INVOKABLE void point(double x, double y, int button, bool down);
    Q_INVOKABLE void wheel(int delta);
    Q_INVOKABLE void mapped(int scan, double x, double y);
    Q_INVOKABLE bool nearRightEdge(int margin) const;
    void setEnabled(bool value);
signals:
    void captureChanged();
    void enabledChanged();
    void pressed(int key, int modifiers, int scan);
protected:
    bool eventFilter(QObject *object, QEvent *event) override;
private:
    QPointer<QWindow> player;
    QmpClient &qmp;
    bool grabbing = false;
    bool enabled = false;
    bool rightCtrl = false;
    bool rightShift = false;
    QSet<int> buttons;
    int touch = 0;
    void button(int button, bool down);
};
