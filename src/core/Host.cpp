#include "Host.h"
#include <QCoreApplication>
#include <QDir>
#include <QProcess>
#include <QRegularExpression>

namespace
{
QString read(const QString &file)
{
    QFile f(file);
    return f.open(QFile::ReadOnly) ? QString::fromUtf8(f.readAll()).trimmed() : QString();
}
QString run(const QString &tool, QStringList args)
{
    QProcess process;
    process.start(tool, args);
    if (!process.waitForFinished(1200)) {
        process.kill();
        process.waitForFinished(100);
        return {};
    }
    return QString::fromUtf8(process.readAllStandardOutput()).trimmed();
}
} // namespace

QVariantList Host::devices(const QString &type)
{
    QVariantList result;
    auto add = [&](const QString &id, const QString &label) {
        result << QVariantMap{{"id", id}, {"label", label}};
    };
    if (type == "mouse") {
        // A composite USB mouse can also have keyboard and vendor-specific interfaces.
        // Identify the relative pointer by its capabilities and its physical USB port.
        QDir inputs("/sys/class/input");
        auto usb = devices("usb");
        for (const auto &event : inputs.entryList({"event*"}, QDir::Dirs)) {
            const auto path = QFileInfo(inputs.filePath(event + "/device")).canonicalFilePath();
            if (path.isEmpty() || QDir(path).entryList({"mouse*"}, QDir::Dirs).isEmpty())
                continue;
            if ((read(path + "/capabilities/rel").section(' ', -1).toULongLong(nullptr, 16) & 3) != 3)
                continue;
            for (const auto &device : usb) {
                auto data = device.toMap();
                const auto id = data["id"].toString();
                const auto parent =
                    QFileInfo("/sys/bus/usb/devices/" + id.section('/', 0, 0)).canonicalFilePath();
                if (parent.isEmpty() || !path.startsWith(parent + "/"))
                    continue;
                auto name = read(path + "/name");
                if (name.contains("USB DEVICE", Qt::CaseInsensitive))
                    name = data["label"].toString().section(" (", 0, 0);
                const auto node = "/dev/input/" + event;
                result << QVariantMap{{"id", id},
                                      {"label", name + " · " + id},
                                      {"node", node},
                                      {"access", ::access(QFile::encodeName(node).constData(), R_OK) == 0}};
                break;
            }
        }
    } else if (type == "mic") {
        add("default", QCoreApplication::translate("Emulator", "Default microphone"));
        for (auto line : run("pactl", {"list", "short", "sources"}).split('\n')) {
            const auto name = line.section('\t', 1, 1);
            if (!name.endsWith(".monitor") && name.contains(QRegularExpression("^[a-zA-Z0-9._:-]+$")))
                add(name, name);
        }
    } else if (type == "gpu") {
        QDir drm("/sys/class/drm");
        for (auto name : drm.entryList({"renderD*"}, QDir::Dirs)) {
            const auto bus = QFileInfo(drm.filePath(name + "/device")).canonicalFilePath().section('/', -1);
            if (!bus.contains(QRegularExpression("^[a-f0-9]{4}:[a-f0-9]{2}:[a-f0-9]{2}[.][0-7]$")))
                continue;
            auto label = run("lspci", {"-s", bus});
            add(bus, label.isEmpty() ? bus : label.section(": ", 1));
        }
    } else if (type == "usb" || type == "camera") {
        QDir usb("/sys/bus/usb/devices");
        for (auto name : usb.entryList({"*-*"}, QDir::Dirs)) {
            if (name.contains(':'))
                continue;
            const auto dir = usb.filePath(name + "/");
            bool video = false, protectedDevice = false, mouse = false, keyboard = false, input = false;
            bool bluetooth = read(dir + "bDeviceClass") == "e0", audio = false, printer = false, game = false;
            for (auto interface : QDir(dir).entryList({"*:*"}, QDir::Dirs)) {
                const auto cls = read(dir + interface + "/bInterfaceClass");
                video |= cls == "0e";
                protectedDevice |= cls == "09" || cls == "08";
                const auto proto = read(dir + interface + "/bInterfaceProtocol");
                mouse |= cls == "03" && proto == "02";
                keyboard |= cls == "03" && proto == "01";
                input |= cls == "03";
                bluetooth |= cls == "e0";
                audio |= cls == "01";
                printer |= cls == "07";
                game |= !QDir(dir + interface + "/input").entryList({"input*"}, QDir::Dirs).isEmpty() &&
                        read(dir + "product").contains("gamepad", Qt::CaseInsensitive);
            }
            if (protectedDevice || video != (type == "camera"))
                continue;
            const auto id = read(dir + "idVendor") + ":" + read(dir + "idProduct");
            if (id.size() != 9)
                continue;
            QString label = read(dir + "product"), vendor = read(dir + "manufacturer");
            for (const auto *path :
                 {"/usr/share/hwdata/usb.ids", "/usr/share/misc/usb.ids", "/usr/share/usb.ids"}) {
                QFile ids(path);
                if (!ids.open(QFile::ReadOnly))
                    continue;
                bool found = false;
                while (!ids.atEnd()) {
                    const auto line = QString::fromUtf8(ids.readLine());
                    if (line.startsWith('#') || line.trimmed().isEmpty())
                        continue;
                    if (!line.startsWith('\t')) {
                        if (found)
                            break;
                        found = line.startsWith(id.left(4) + " ");
                        if (found && vendor.isEmpty())
                            vendor = line.mid(4).trimmed();
                    } else if (found && line.startsWith("\t" + id.right(4) + " ")) {
                        if (label.isEmpty() || label == "USB DEVICE")
                            label = line.mid(5).trimmed();
                        break;
                    }
                }
                break;
            }
            if (!vendor.isEmpty() && !label.startsWith(vendor, Qt::CaseInsensitive))
                label = vendor + " " + label;
            QString kind = QCoreApplication::translate("Emulator", "USB device"),
                    icon = "drive-removable-media-usb";
            if (video) {
                kind = QCoreApplication::translate("Emulator", "Camera");
                icon = "camera-web";
            } else if (bluetooth) {
                kind = "Bluetooth";
                icon = "preferences-system-bluetooth";
            } else if (keyboard && label.contains("keyboard", Qt::CaseInsensitive)) {
                kind = QCoreApplication::translate("Emulator", "Keyboard");
                icon = "input-keyboard";
            } else if (mouse && keyboard) {
                kind = QCoreApplication::translate("Emulator", "Mouse and keyboard receiver");
                icon = "input-mouse";
            } else if (mouse) {
                kind = QCoreApplication::translate("Emulator", "Mouse");
                icon = "input-mouse";
            } else if (keyboard) {
                kind = QCoreApplication::translate("Emulator", "Keyboard");
                icon = "input-keyboard";
            } else if (audio) {
                kind = QCoreApplication::translate("Emulator", "Audio");
                icon = "audio-card";
            } else if (printer) {
                kind = QCoreApplication::translate("Emulator", "Printer");
                icon = "printer";
            } else if (game) {
                kind = QCoreApplication::translate("Emulator", "Gamepad");
                icon = "input-gaming";
            } else if (input) {
                kind = QCoreApplication::translate("Emulator", "Input device");
                icon = "preferences-desktop-peripherals";
            }
            const auto node = QString("/dev/bus/usb/%1/%2")
                                  .arg(read(dir + "busnum").toInt(), 3, 10, QChar('0'))
                                  .arg(read(dir + "devnum").toInt(), 3, 10, QChar('0'));
            result << QVariantMap{{"node", node},
                                  {"access", ::access(QFile::encodeName(node).constData(), R_OK | W_OK) == 0},
                                  {"id", name + "/" + id},
                                  {"label", label.trimmed() + " (" + id + ", " + name + ")"},
                                  {"kind", kind},
                                  {"icon", icon},
                                  {"input", input}};
        }
    }
    return result;
}

bool Host::has(const QString &type, const QString &device)
{
    if (device.isEmpty())
        return true;
    for (auto value : devices(type))
        if (value.toMap()["id"].toString() == device)
            return true;
    return false;
}
