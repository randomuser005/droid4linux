#include "SdlWindow.h"

#include <QGuiApplication>
#include <xcb/xcb.h>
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
}

QWindow *findSdlWindow(qint64 pid)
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
            return QWindow::fromWinId(windows[i]);
    }
    return nullptr;
}
