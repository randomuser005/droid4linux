# Bliss OS 16.9.7. The host checks the ZIP hash before adding it to initrd.
# Keep all files in RAM. Roll back partial mounts before Android starts.
(
    set -e
    sys=/android/system
    root=/tmp/d4l-houdini
    mounts=
    trap 'for target in $mounts; do umount "$target" || :; done' EXIT
    mkdir "$root"
    cd "$root"
    busybox unzip -q /houdini.zip
    cd vendor_intel_proprietary_houdini-*/prebuilts
    chmod 755 bin/houdini bin/houdini64
    for part in system system/vendor; do
        file=/android/$part/build.prop
        grep -qx 'ro.dalvik.vm.native.bridge=libndk_translation.so' "$file"
        copy="$root/${part##*/}.prop"
        sed -e 's/^ro.dalvik.vm.native.bridge=libndk_translation.so$/ro.dalvik.vm.native.bridge=libhoudini.so/' \
            -e '/^ro.ndk_translation.version=/d' "$file" > "$copy"
        chmod 600 "$copy"
        mount --bind "$copy" "$file"
        mounts="$file $mounts"
    done
    for dir in lib lib64 bin; do
        mount -t overlay overlay -o "ro,lowerdir=$PWD/$dir:$sys/$dir" "$sys/$dir"
        mounts="$sys/$dir $mounts"
    done
    trap - EXIT
)
