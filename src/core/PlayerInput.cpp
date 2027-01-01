#include "PlayerInput.h"
#include "Host.h"
#include <QCoreApplication>
#include <QCursor>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QWheelEvent>
#include <cerrno>
#include <cmath>
#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>

namespace
{
// Qt can deliver key events without a native scan code through input methods.
int scanCode(const QKeyEvent &event)
{
    if (event.nativeScanCode())
        return int(event.nativeScanCode());
    const int k = event.key();
    static constexpr int codes[] = {38, 56, 54, 40, 26, 41, 42, 43, 31, 44, 45, 46, 58,
                                    57, 32, 33, 24, 27, 39, 28, 30, 55, 25, 53, 29, 52};
    if (k >= Qt::Key_A && k <= Qt::Key_Z)
        return codes[k - Qt::Key_A];
    if (k >= Qt::Key_1 && k <= Qt::Key_9)
        return 10 + k - Qt::Key_1;
    static const QHash<int, int> special{{Qt::Key_0, 19},      {Qt::Key_Space, 65},  {Qt::Key_Escape, 9},
                                         {Qt::Key_Return, 36}, {Qt::Key_Enter, 104}, {Qt::Key_Backspace, 22},
                                         {Qt::Key_Tab, 23},    {Qt::Key_Shift, 50},  {Qt::Key_Control, 37},
                                         {Qt::Key_Alt, 64},    {Qt::Key_Left, 113},  {Qt::Key_Right, 114},
                                         {Qt::Key_Up, 111},    {Qt::Key_Down, 116},  {Qt::Key_Delete, 119}};
    return special.value(k);
}
} // namespace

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
    return pos.x() >= player->width() - margin && pos.x() < player->width() && pos.y() >= 0 &&
           pos.y() < player->height();
}

bool PlayerInput::grab()
{
    if (grabbing)
        return true;
    if (!enabled || !player || !player->isActive() || !player->setMouseGrabEnabled(true))
        return false;
    grabbing = true;
    player->setCursor(Qt::BlankCursor);
    QCursor::setPos(player->mapToGlobal(QPoint(player->width() / 2, player->height() / 2)));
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
    emit cleared();
    rightCtrl = rightShift = false;
    qmp.releaseKeys();
    touch = 0;
    const auto held = buttons;
    for (auto b : held)
        button(b, false);
}

void PlayerInput::button(int b, bool down)
{
    const auto name = b == Qt::LeftButton     ? "left"
                      : b == Qt::RightButton  ? "right"
                      : b == Qt::MiddleButton ? "middle"
                                              : nullptr;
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
        closePointer();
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
        if (scan == 105)
            rightCtrl = down;
        if (scan == 62)
            rightShift = down;
        if ((grabbing || pointerVisible()) && rightCtrl && rightShift) {
            closePointer();
            release();
            return true;
        }
        if (down) {
            emit pressed(k.key(), int(k.modifiers()), scan);
        } else {
            emit lifted(k.key(), scan);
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
        const auto center = QPoint(player->width() / 2, player->height() / 2);
        const auto delta = static_cast<QMouseEvent *>(event)->position().toPoint() - center;
        if (!delta.isNull()) {
            if (aiming)
                emit relative(delta.x(), delta.y());
            else
                qmp.motion(delta.x(), delta.y(), true);
            QCursor::setPos(player->mapToGlobal(center));
        }
        return true;
    }
    if (type == QEvent::MouseButtonPress || type == QEvent::MouseButtonDblClick ||
        type == QEvent::MouseButtonRelease) {
        const auto b = static_cast<QMouseEvent *>(event)->button();
        if (aiming)
            emit mouseButton(b, type != QEvent::MouseButtonRelease);
        else
            button(b, type != QEvent::MouseButtonRelease);
        return true;
    }
    if (type == QEvent::Wheel) {
        if (aiming)
            emit scrolled(static_cast<QWheelEvent *>(event)->angleDelta().y());
        else
            wheel(static_cast<QWheelEvent *>(event)->angleDelta().y());
        return true;
    }
    return false;
}

void PlayerInput::selectPointer(const QString &id, QSize size)
{
    closePointer();
    mouseId = id;
    mouseArea = size;
    position = {.5, .5};
}

void PlayerInput::closePointer()
{
    if (mouseFd < 0)
        return;
    mouseNotifier->setEnabled(false);
    mouseNotifier->deleteLater();
    mouseNotifier = nullptr;
    ::close(mouseFd); // releases EVIOCGRAB even if the device has been unplugged
    mouseFd = -1;
    moving = false;
    release();
    emit pointerChanged();
}

void PlayerInput::pointerFocus(bool active, bool portrait)
{
    if (!active || mouseId.isEmpty()) {
        closePointer();
        return;
    }
    if ((mouseArea.width() < mouseArea.height()) != portrait)
        mouseArea.transpose();
    if (mouseFd >= 0 || !player || !player->isActive() || !mouseArea.isValid())
        return;
    for (const auto &item : Host::devices("mouse")) {
        const auto device = item.toMap();
        if (device["id"].toString() != mouseId)
            continue;
        int fd = ::open(QFile::encodeName(device["node"].toString()).constData(),
                        O_RDONLY | O_CLOEXEC | O_NONBLOCK | O_NOFOLLOW);
        if (fd < 0)
            break;
        unsigned long rel = 0;
        unsigned char buttons[KEY_CNT / 8] = {};
        for (int button : {BTN_LEFT, BTN_RIGHT, BTN_MIDDLE})
            buttons[button / 8] |= 1u << (button % 8);
        // Drop keyboard codes in the kernel, even on a mixed HID interface.
        input_mask mask{EV_KEY, sizeof(buttons), reinterpret_cast<quintptr>(buttons)};
        if (::ioctl(fd, EVIOCGBIT(EV_REL, sizeof(rel)), &rel) < 0 || (rel & 3) != 3 ||
            ::ioctl(fd, EVIOCSMASK, &mask) < 0 || ::ioctl(fd, EVIOCGRAB, 1) < 0) {
            ::close(fd);
            break;
        }
        attachPointer(fd);
        return;
    }
    emit mouseFailed(QCoreApplication::translate(
        "Emulator", "Mouse unavailable. Reconnect it and check Linux input permissions."));
}

void PlayerInput::attachPointer(int fd)
{
    mouseFd = fd;
    mouseNotifier = new QSocketNotifier(fd, QSocketNotifier::Read, this);
    connect(mouseNotifier, &QSocketNotifier::activated, this, &PlayerInput::readPointer);
    emit pointerChanged();
}

void PlayerInput::readPointer()
{
    // Consume only movement, primary buttons and wheel from the selected mouse.
    // Never forward keyboard events from a composite receiver.
    input_event events[64];
    const auto count = ::read(mouseFd, events, sizeof(events));
    if (count <= 0) {
        if (!count || (errno != EAGAIN && errno != EINTR))
            closePointer();
        return;
    }
    for (int i = 0; i < int(count / sizeof(input_event)); ++i) {
        const auto &e = events[i];
        if (e.type == EV_REL && (e.code == REL_X || e.code == REL_Y)) {
            auto &axis = e.code == REL_X ? position.rx() : position.ry();
            axis = qBound(
                0., axis + double(e.value) / (e.code == REL_X ? mouseArea.width() : mouseArea.height()), 1.);
            moving = true;
        } else if (e.type == EV_KEY && e.code >= BTN_LEFT && e.code <= BTN_MIDDLE) {
            point(position.x(), position.y(),
                  e.code == BTN_LEFT    ? Qt::LeftButton
                  : e.code == BTN_RIGHT ? Qt::RightButton
                                        : Qt::MiddleButton,
                  e.value != 0);
        } else if (e.type == EV_REL && e.code == REL_WHEEL) {
            point(position.x(), position.y(), 0, false);
            wheel(e.value);
        } else if (e.type == EV_SYN && e.code == SYN_REPORT && moving) {
            point(position.x(), position.y(), 0, false);
            moving = false;
            emit pointerChanged();
        }
    }
}
