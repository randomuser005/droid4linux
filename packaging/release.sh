#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
export QT_ROOT=$(realpath "${QT_ROOT:-build/qt/6.8.3/gcc_64}")
installer=$(realpath "${INSTALLER_SOURCE:-../droid4linux-installer}")
out="$installer/dist"
mkdir -p "$out"
version=$(awk '/^project\(droid4linux / {print $3}' CMakeLists.txt)
build() {
    cmake -S "$1" -B "$2" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$QT_ROOT" "${@:3}"
    cmake --build "$2" -j6
}
bash packaging/venus/build.sh
build . build/native
export EMULATOR_BINARY="$out/droid4linux-linux-x86_64"
install -m755 build/native/droid4linux "$EMULATOR_BINARY"
strip --strip-unneeded "$EMULATOR_BINARY"
build "$installer" "$installer/build-portable" -DEMULATOR_VERSION="$version" -DEMULATOR_BINARY="$EMULATOR_BINARY"
export APPIMAGETOOL=${APPIMAGETOOL:-$PWD/build/tools/squashfs-root/AppRun}
export RUNTIME=${RUNTIME:-$PWD/build/tools/runtime}
bash "$installer/packaging/appimage.sh" "$installer/build-portable/droid4linux-installer" "$out/droid4linux-installer-x86_64.AppImage"
install -m644 guest/droid4linux-integration.apk "$out/"
(cd "$out" && sha256sum droid4linux-integration.apk droid4linux-installer-x86_64.AppImage droid4linux-linux-x86_64 >SHA256SUMS)
