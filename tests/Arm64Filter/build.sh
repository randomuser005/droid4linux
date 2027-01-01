#!/usr/bin/env bash
# Produce two test-only APKs from identical source, each with just one ABI.
set -euo pipefail
cd "$(dirname "$0")/../.."
tools=${BUILD_TOOLS:-${ANDROID_HOME:?}/build-tools/36.0.0}
platform=${ANDROID_JAR:-${ANDROID_HOME:?}/platforms/android-34/android.jar}
ndk=${ANDROID_NDK_HOME:?}/toolchains/llvm/prebuilt/linux-x86_64/bin
src=tests/Arm64Filter
out=build/arm64-filter
mkdir -p "$out"
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
mkdir "$work/classes" "$work/dex"
"$tools/aapt2" link -I "$platform" --manifest "$src/AndroidManifest.xml" -o "$work/base.apk"
javac --release 8 -Xlint:-options -cp "$platform" -d "$work/classes" "$src/Probe.java"
jar cf "$work/probe.jar" -C "$work/classes" .
"$tools/d8" --lib "$platform" --min-api 26 --output "$work/dex" "$work/probe.jar"
keytool -genkeypair -keystore "$work/test.p12" -storepass disposable -alias test \
    -dname CN=BridgeCheck -keyalg RSA -validity 7
for abi in x86_64 arm64-v8a; do
    cpu=$abi
    if [[ $abi == arm64-v8a ]]; then cpu=aarch64; fi
    mkdir -p "$work/$abi/lib/$abi"
    "$ndk/$cpu-linux-android33-clang" -shared -fPIC -Wall -Wextra -O2 \
        "$src/Probe.c" -o "$work/$abi/lib/$abi/libprobe.so"
    cp "$work/base.apk" "$work/test.apk"
    jar uf "$work/test.apk" -C "$work/dex" classes.dex -C "$work/$abi" lib
    "$tools/zipalign" -f 4 "$work/test.apk" "$work/aligned.apk"
    "$tools/apksigner" sign --ks "$work/test.p12" --ks-pass pass:disposable \
        --out "$out/$abi.apk" "$work/aligned.apk"
    "$tools/apksigner" verify "$out/$abi.apk"
done
