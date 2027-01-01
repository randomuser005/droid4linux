#include "Venus.h"

#include <QDir>
#include <QFile>

bool Venus::stageRenderer(const QString &directory)
{
    // Keep these libraries private to the QEMU child and its render server.
    if (directory.contains(':') || !QDir().mkdir(directory))
        return false;
    for (const QString &name : {QString("libvirglrenderer.so.1"), QString("virgl_render_server"), QString("COPYING")}) {
        if (!QFile::copy(":/venus/" + name, directory + "/" + name))
            return false;
    }
    const auto server = directory + "/virgl_render_server";
    return QFile::setPermissions(server, QFile::ReadOwner | QFile::ExeOwner) && QFileInfo(server).isExecutable();
}

bool Venus::accelerated(const QString &device)
{
    const auto name = device.trimmed().toLower();
    return name.contains("venus") && !name.contains("swiftshader") &&
           !name.contains("llvmpipe") && !name.contains("lavapipe") && !name.contains("softpipe");
}
