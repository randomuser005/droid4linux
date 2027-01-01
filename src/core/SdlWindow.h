#pragma once
#include <QWindow>

class GuestLink;
QWindow *findSdlWindow(qint64 pid, GuestLink &guest);
