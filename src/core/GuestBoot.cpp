#include "QemuLauncher.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>

namespace {
// Linux accepts an aligned, uncompressed newc archive after a compressed
// initramfs. Supply one Bliss startup hook without unpacking guest files.
void entry(QByteArray &image, const QByteArray &name, const QByteArray &data)
{
    auto align = [&image] { while (image.size() % 4) image += '\0'; };
    align();
    image += "070701";
    const int fields[] = {1, data.isEmpty() ? 0 : 0100644, 0, 0, 1, 0,
                          int(data.size()), 0, 0, 0, 0, int(name.size()) + 1, 0};
    for (int field : fields)
        image += QByteArray::number(field, 16).rightJustified(8, '0');
    image += name;
    image += '\0';
    align();
    image += data;
    align();
}
}

QStringList QemuLauncher::bootHooks() const
{
    QStringList hooks;
    if (options.value("legacy").toBool())
        return hooks;
    if (venus && !options.value("software").toBool())
        hooks << "venus";
    if (options.value("armTranslator") == "houdini")
        hooks << "houdini";
    else if (options.value("arm64Compat", true).toBool())
        hooks << "arm64";
    return hooks;
}

QString QemuLauncher::compatInitrd() const
{
    const auto hooks = bootHooks();
    return hooks.isEmpty() ? QString() : runtime + "/" + hooks.join('-') + "-initrd.img";
}

QString QemuLauncher::prepareInitrd() const
{
    const auto destination = compatInitrd();
    if (destination.isEmpty())
        return {};
    const auto hooks = bootHooks();
    const bool houdini = hooks.contains("houdini");
    const auto unsupported = houdini ? QCoreApplication::translate("Emulator",
        "Houdini requires Bliss OS 16.9.7. Choose the image translator in instance settings.") : QString();
    const auto initrd = (diskDir.isEmpty() ? runtime : diskDir) + "/initrd.img";
    // Both official 16.9.7 editions use the same initrd. Other releases
    // keep their own boot logic and drivers, even if the filename matches.
    QFile source(initrd);
    if (source.size() != 8492807)
        return unsupported;
    const auto error = QCoreApplication::translate("Emulator", "Could not prepare the temporary Android boot image. Check the runtime directory.");
    if (!source.open(QIODevice::ReadOnly))
        return error;
    auto image = source.readAll();
    if (source.error() != QFile::NoError)
        return error;
    if (QCryptographicHash::hash(image, QCryptographicHash::Sha256).toHex() !=
        "f350030b9056d550daa9ea3a96ab0d91c7115c1052699fdfe0a500f0fc27ba23")
        return unsupported;
    if (houdini) {
        // The ZIP becomes part of early guest boot. Accept only the tested
        // revision and append the very bytes we verified, never a second read.
        QFile file(options.value("houdiniZip").toString());
        constexpr qint64 size = 75152963;
        const auto invalid = QCoreApplication::translate("Emulator",
            "Missing or unsupported Houdini ZIP. Select the verified 14.0.0 com1.3 archive or the image translator.");
        if (!QFileInfo(file).isFile() || file.size() != size || !file.open(QIODevice::ReadOnly))
            return invalid;
        const auto zip = file.read(size);
        if (zip.size() != size || QCryptographicHash::hash(zip, QCryptographicHash::Sha256).toHex() !=
            "2e82cdc88ddc4d418f7fb861aeebb7c49c83a91b97f57da10510b5e1146a4ed5")
            return invalid;
        entry(image, "houdini.zip", zip);
    }
    QByteArray script;
    for (const auto &name : hooks) {
        QFile hook(":/guest/" + name + ".sh");
        if (!hook.open(QIODevice::ReadOnly))
            return error;
        const auto data = hook.readAll();
        if (data.isEmpty() || hook.error() != QFile::NoError)
            return error;
        script += data + '\n';
    }
    entry(image, "scripts/9-droid4linux", script);
    entry(image, "TRAILER!!!", {});
    QSaveFile output(destination);
    if (!output.open(QIODevice::WriteOnly) || output.write(image) != image.size() || !output.commit())
        return error;
    return {};
}
