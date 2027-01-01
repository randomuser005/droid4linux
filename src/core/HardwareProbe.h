#pragma once

#include <QString>

struct HardwareProbe {
    bool kvm = false;
    bool honorGuestPat = false;
    bool qemu = false;
    bool virgl = false;
    bool venus = false;
    bool egl = false;
    bool vulkan = false;
    bool adb = false;
    QString gpu;
    QString version;

    static HardwareProbe detect();
    QString report() const;
};
