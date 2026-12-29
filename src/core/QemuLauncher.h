#pragma once

#include <QStringList>

struct QemuLauncher {
    QString image;
    QString runtime;
    bool venus = false;
    int memoryMb = 4096;
    int cores = 4;

    QString resolution = "1280x720";
    bool internet = true;
    QString diskDir;

    QString prepare() const;
    QStringList arguments() const;
    QString qmpPath() const { return runtime + "/qmp.sock"; }
    QString adbSerial() const { return "localfilesystem:" + runtime + "/adb.sock"; }
};
