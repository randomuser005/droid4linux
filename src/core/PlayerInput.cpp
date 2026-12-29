#include "PlayerInput.h"
#include <QCursor>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QWheelEvent>
#include <cmath>

namespace {
// Qt can deliver key events without a native scan code through input methods.
int scanCode(const QKeyEvent &event)
{
    if (event.nativeScanCode())
        return int(event.nativeScanCode());
    const int k = event.key();
    static constexpr int codes[] = {38,56,54,40,26,41,42,43,31,44,45,46,58,57,32,33,24,27,39,28,30,55,25,53,29,52};
    if (k >= Qt::Key_A && k <= Qt::Key_Z)
        return codes[k - Qt::Key_A];
    if (k >= Qt::Key_1 && k <= Qt::Key_9)
        return 10 + k - Qt::Key_1;
    static const QHash<int,int> special{{Qt::Key_0,19}, {Qt::Key_Space,65}, {Qt::Key_Escape,9},
        {Qt::Key_Return,36}, {Qt::Key_Enter,104}, {Qt::Key_Backspace,22}, {Qt::Key_Tab,23},
        {Qt::Key_Shift,50}, {Qt::Key_Control,37}, {Qt::Key_Alt,64}, {Qt::Key_Left,113},
        {Qt::Key_Right,114}, {Qt::Key_Up,111}, {Qt::Key_Down,116}, {Qt::Key_Delete,119}};
    return special.value(k);
}
}

void PlayerInput::bind(QWindow *window)
{
    if (player)
        player->removeEventFilter(this);
    player = window;
    if (player)
        player->installEventFilter(this);
}

void PlayerInput::setEnabled(bool value)
{
    if (value == enabled)
        return;
    if (!value)
        release();
    enabled = value;
    emit enabledChanged();
}

bool PlayerInput::nearRightEdge(int margin) const
{
    if (!player || !player->isActive() || grabbing)
        return false;
    const auto pos = player->mapFromGlobal(QCursor::pos());
    return pos.x() >= player->width() - margin && pos.x() < player->width()
        && pos.y() >= 0 && pos.y() < player->height();
}

bool PlayerInput::grab()
{
    if (grabbing)
        return true;
    if (!enabled || !player || !player->isActive() || !player->setMouseGrabEnabled(true))
        return false;
    grabbing = true;
    player->setCursor(Qt::BlankCursor);
    QCursor::setPos(player->mapToGlobal(QPoint(player->width()/2, player->height()/2)));
    emit captureChanged();
    return true;
}

void PlayerInput::release()
{
    if (grabbing) {
        grabbing = false;
        if (player) {
            player->setMouseGrabEnabled(false);
            player->unsetCursor();
        }
        emit captureChanged();
    }
    rightCtrl = rightShift = false;
    qmp.releaseKeys();
    touch = 0;
    const auto held = buttons;
    for (auto b : held)
        button(b, false);
}

void PlayerInput::button(int b, bool down)
{
    const auto name = b == Qt::LeftButton ? "left" : b == Qt::RightButton ? "right" :
                      b == Qt::MiddleButton ? "middle" : nullptr;
    if (!name || buttons.contains(b) == down)
        return;
    if (down)
        buttons.insert(b);
    else
        buttons.remove(b);
    qmp.button(name, down);
}

void PlayerInput::point(double x, double y, int b, bool down)
{
    if (!enabled || grabbing || touch || !std::isfinite(x) || !std::isfinite(y))
        return;
    qmp.motion(qRound(qBound(0., x, 1.) * 32767), qRound(qBound(0., y, 1.) * 32767), false);
    button(b, down);
}

void PlayerInput::wheel(int delta)
{
    if (enabled && delta) {
        const auto direction = delta > 0 ? "wheel-up" : "wheel-down";
        qmp.button(direction, true);
        qmp.button(direction, false);
    }
}

void PlayerInput::key(int scan, bool down)
{
    if (enabled)
        qmp.keyboard(scan, down);
}

void PlayerInput::mapped(int scan, double x, double y)
{
    if (!enabled || !scan)
        return;
    // Use the same absolute pointer as a screen press, with no per-tap process.
    if (touch)
        button(Qt::LeftButton, false);
    qmp.motion(qRound(qBound(0., x, 1.) * 32767), qRound(qBound(0., y, 1.) * 32767), false);
    button(Qt::LeftButton, true);
    touch = scan;
}

bool PlayerInput::eventFilter(QObject *object, QEvent *event)
{
    if (object != player)
        return false;
    const auto type = event->type();
    if (type == QEvent::WindowDeactivate || type == QEvent::Hide) {
        release();
        return false;
    }
    if (!enabled)
        return false;
    if (type == QEvent::KeyPress || type == QEvent::KeyRelease) {
        const auto &k = *static_cast<QKeyEvent *>(event);
        if (k.isAutoRepeat())
            return true;
        const bool down = type == QEvent::KeyPress;
        const auto scan = scanCode(k);
        if (scan == 105) rightCtrl = down;
        if (scan == 62) rightShift = down;
        if (grabbing && rightCtrl && rightShift) {
            release();
            return true;
        }
        if (down) {
            emit pressed(k.key(), int(k.modifiers()), scan);
        } else {
            if (scan && touch == scan) {
                touch = 0;
                button(Qt::LeftButton, false);
            }
            qmp.keyboard(scan, false);
        }
        return true;
    }
    if (!grabbing)
        return false;
    if (type == QEvent::MouseMove) {
        const auto center = QPoint(player->width()/2, player->height()/2);
        const auto delta = static_cast<QMouseEvent *>(event)->position().toPoint() - center;
        if (!delta.isNull()) {
            qmp.motion(delta.x(), delta.y(), true);
            QCursor::setPos(player->mapToGlobal(center));
        }
        return true;
    }
    if (type == QEvent::MouseButtonPress || type == QEvent::MouseButtonDblClick || type == QEvent::MouseButtonRelease) {
        button(static_cast<QMouseEvent *>(event)->button(), type != QEvent::MouseButtonRelease);
        return true;
    }
    if (type == QEvent::Wheel) {
        wheel(static_cast<QWheelEvent *>(event)->angleDelta().y());
        return true;
    }
    return false;
}
