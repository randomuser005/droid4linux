#pragma once

#include "QmpClient.h"
#include <QPointer>
#include <QSocketNotifier>
#include <QWindow>

// Own input for just one player. The SDL child is a display surface only.
class PlayerInput final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool pointerVisible READ pointerVisible NOTIFY pointerChanged)
    Q_PROPERTY(QPointF pointer READ pointer NOTIFY pointerChanged)
    Q_PROPERTY(bool captured READ captured NOTIFY captureChanged)
    Q_PROPERTY(bool enabled MEMBER enabled WRITE setEnabled NOTIFY enabledChanged)
  public:
    explicit PlayerInput(QmpClient &client) : qmp(client) {}
    ~PlayerInput() override
    {
        closePointer();
        release();
    }
    void selectPointer(const QString &id, QSize size);
    bool pointerVisible() const { return mouseFd >= 0; }
    QPointF pointer() const { return position; }
    Q_INVOKABLE void pointerFocus(bool active, bool portrait);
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
    void pointerChanged();
    void mouseFailed(const QString &message);
    void captureChanged();
    void enabledChanged();
    void pressed(int key, int modifiers, int scan);
    void lifted(int key, int scan);
    void cleared();
    void relative(int x, int y);
    void mouseButton(int button, bool down);
    void scrolled(int delta);

  public:
    Q_PROPERTY(bool aiming MEMBER aiming)
    bool aiming = false;

  protected:
    bool eventFilter(QObject *object, QEvent *event) override;

  private:
    friend class InputTests;
    void attachPointer(int fd);
    void closePointer();
    void readPointer();
    int mouseFd = -1;
    QSocketNotifier *mouseNotifier = nullptr;
    QString mouseId;
    QPointF position{0.5, 0.5};
    QSize mouseArea;
    bool moving = false;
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
