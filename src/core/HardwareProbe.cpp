#include <QCoreApplication>
#include "HardwareProbe.h"

#include <fcntl.h>
#include <unistd.h>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QVersionNumber>
#include <linux/kvm.h>
#include <sys/ioctl.h>

static QString probe(const QString &program, const QStringList &args)
{
    QProcess proc;
    proc.start(program, args);
    if (!proc.waitForFinished(5000)) {
        proc.kill();
        proc.waitForFinished();
        return {};
    }
    return proc.exitStatus() == QProcess::NormalExit && (proc.exitCode() == 0 || program == "eglinfo")
        ? QString::fromUtf8(proc.readAllStandardOutput()) : QString();
}

HardwareProbe HardwareProbe::detect()
{
    HardwareProbe h;
    const int fd = open("/dev/kvm", O_RDWR | O_CLOEXEC);
    if (fd >= 0) {
        h.kvm = ioctl(fd, KVM_GET_API_VERSION, 0) == KVM_API_VERSION;
#if defined(KVM_CAP_DISABLE_QUIRKS2) && defined(KVM_X86_QUIRK_IGNORE_GUEST_PAT)
        const int quirks = ioctl(fd, KVM_CHECK_EXTENSION, KVM_CAP_DISABLE_QUIRKS2);
        h.honorGuestPat = quirks > 0 && (quirks & KVM_X86_QUIRK_IGNORE_GUEST_PAT);
#endif
        close(fd);
    }
    const QString qemu = "qemu-system-x86_64";
    h.version = QRegularExpression(R"(version (\d+\.\d+(?:\.\d+)?))")
                    .match(probe(qemu, {"--version"})).captured(1);
    h.honorGuestPat &= QVersionNumber::fromString(h.version) >= QVersionNumber(11, 0);
    h.qemu = QVersionNumber::fromString(h.version) >= QVersionNumber(9, 2)
        && probe(qemu, {"-display", "help"}).split('\n').contains("sdl");
    const auto options = probe(qemu, {"-device", "virtio-gpu-gl-pci,help"});
    h.virgl = options.contains("virtio-gpu-gl-pci options:");
    h.venus = h.virgl && options.contains("venus=") && options.contains("blob=") && options.contains("hostmem=");
    const auto vk = probe("vulkaninfo", {"--summary"});
    h.gpu = QRegularExpression(R"(deviceName\s*=\s*([^\n]+))").match(vk).captured(1).trimmed();
    h.vulkan = !h.gpu.isEmpty();
    const auto egl = probe("eglinfo", {"-B"});
    h.egl = egl.contains("EGL version string:");
    if (h.gpu.isEmpty())
        h.gpu = QRegularExpression(R"(OpenGL core profile renderer: ([^\n]+))").match(egl).captured(1);
    h.adb = !QStandardPaths::findExecutable("adb").isEmpty();
    return h;
}

QString HardwareProbe::report() const
{
    QStringList lines;
    auto check = [&](bool ok, const QString &name) {
        lines << (ok ? "✓  " : "×  ") + name;
    };
    check(kvm, "KVM");
    check(qemu, "QEMU " + version + " + SDL");
    check(virgl, QCoreApplication::translate("Emulator", "VirGL device"));
    check(venus, QCoreApplication::translate("Emulator", "Venus support"));
    check(egl, QCoreApplication::translate("Emulator", "Host EGL"));
    check(vulkan, QCoreApplication::translate("Emulator", "Host Vulkan"));
    check(adb, "ADB");
    if (!gpu.isEmpty())
        lines << gpu;
    return lines.join('\n');
}
