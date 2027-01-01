#include "SdlWindow.h"
#include "GuestLink.h"

#include <QGuiApplication>
#include <xcb/xcb.h>
#include <xcb/shape.h>
#include <memory>

namespace {
template <typename T>
auto owned(T *ptr)
{
    return std::unique_ptr<T, decltype(&free)>(ptr, free);
}

xcb_atom_t atom(xcb_connection_t *c, const QByteArray &name)
{
    auto cookie = xcb_intern_atom(c, true, name.size(), name.constData());
    auto reply = owned(xcb_intern_atom_reply(c, cookie, nullptr));
    return reply ? reply->atom : xcb_atom_t(XCB_ATOM_NONE);
}

auto property(xcb_connection_t *c, xcb_window_t window, xcb_atom_t key, xcb_atom_t type)
{
    auto cookie = xcb_get_property(c, false, window, key, type, 0, 4096);
    return owned(xcb_get_property_reply(c, cookie, nullptr));
}

// SDL tries to center a top-level window on each display mode change. Give
// it a private X11 parent, so those requests cannot move it over the Qt UI.
QWindow *embed(xcb_connection_t *c, xcb_window_t id, GuestLink &guest)
{
    auto *child = QWindow::fromWinId(id);
    if (!child)
        return nullptr;

    auto *viewport = new QWindow;
    viewport->setFlags(Qt::FramelessWindowHint);
    const auto parent = xcb_window_t(viewport->winId());
    const auto attrs = owned(xcb_get_window_attributes_reply(
        c, xcb_get_window_attributes(c, parent), nullptr));
    if (!attrs) {
        delete viewport;
        delete child;
        return nullptr;
    }
    // Only this viewport redirects requests from other clients. Qt's own
    // connection can still resize its child as the layout changes.
    const uint32_t mask = attrs->your_event_mask | XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT;
    const auto request = xcb_change_window_attributes_checked(c, parent, XCB_CW_EVENT_MASK, &mask);
    if (auto error = owned(xcb_request_check(c, request))) {
        delete viewport;
        delete child;
        return nullptr;
    }
    // Leave pointer focus with the Qt player even when the Android screen
    // is clicked. The player routes both pointer and keyboard through QMP.
    xcb_shape_rectangles(c, XCB_SHAPE_SO_SET, XCB_SHAPE_SK_INPUT,
                         XCB_CLIP_ORDERING_UNSORTED, parent, 0, 0, 0, nullptr);
    child->setParent(viewport);
    // The Android compositor letterboxes a rotated logical display into the
    // physical framebuffer. Clip the bars inside the native child window.
    const auto fit = [viewport, child, &guest] {
        if (viewport->size().isEmpty()) return;
        int w=viewport->width(),h=viewport->height();
        const auto ratio=guest.physicalAspect();
        if (ratio>0.2 && ratio<5 && qAbs(ratio-double(w)/h)>0.03) {
            if (ratio>double(w)/h) w=qRound(h*ratio);
            else h=qRound(w/ratio);
        }
        child->setGeometry((viewport->width()-w)/2,(viewport->height()-h)/2,w,h);
    };
    QObject::connect(&guest,&GuestLink::aspectChanged,child,fit);
    QObject::connect(viewport, &QWindow::widthChanged, child, fit);
    QObject::connect(viewport, &QWindow::heightChanged, child, fit);
    fit();
    child->show();
    return viewport;
}
}

QWindow *findSdlWindow(qint64 pid, GuestLink &guest)
{
    auto *x11 = qGuiApp->nativeInterface<QNativeInterface::QX11Application>();
    if (!x11 || pid <= 0)
        return nullptr;
    auto *c = x11->connection();
    const auto root = xcb_setup_roots_iterator(xcb_get_setup(c)).data->root;
    const auto clients = atom(c, "_NET_CLIENT_LIST");
    const auto process = atom(c, "_NET_WM_PID");
    if (!clients || !process)
        return nullptr;
    auto list = property(c, root, clients, XCB_ATOM_WINDOW);
    if (!list || list->format != 32)
        return nullptr;
    const auto *windows = static_cast<const xcb_window_t *>(xcb_get_property_value(list.get()));
    for (uint32_t i = 0; i < list->value_len; ++i) {
        auto owner = property(c, windows[i], process, XCB_ATOM_CARDINAL);
        if (owner && owner->format == 32 && owner->value_len == 1
            && *static_cast<uint32_t *>(xcb_get_property_value(owner.get())) == pid)
            return embed(c, windows[i],guest);
    }
    return nullptr;
}
