# Sourced by the Bliss OS 16.9.7 initrd before Android starts.
# Mesa 24.0.8 requires CROSS_DEVICE even with a single virtio GPU. QEMU
# supports sharing but not cross-device UUIDs. As in newer Mesa, omit that
# requirement and the corresponding blob flag. Only touch known HAL copies.
(
    set -e
    for abi in lib64 lib; do
        hal=/android/system/vendor/$abi/hw/vulkan.virtio.so
        copy=/tmp/venus-$abi.so
        case "$abi" in
            lib64)
                before=93e09ffc00493a9273125842b99fc7a64198d6d64cc522dd2a1ba5e366f73eda
                after=b222acbeeb09f32ce91fe9a33b6ddec0db63b7daed58eea9e96a880cc5d2ba7a
                param=864179 jump='\353\116' flag=867517
                ;;
            lib)
                before=f13788e968b48c84f5709888d0d54d4c91a1cb05b31dc2444da635e0ce038efb
                after=163482859c1100622265a672e667b9c2b74eec0b4841cc571c3f14f41ffb7a0c
                param=724669 jump='\353\150' flag=728207
                ;;
        esac
        [ -f "$hal" ] || continue
        [ "$(sha256sum "$hal" | cut -d ' ' -f 1)" = "$before" ] || continue
        cp "$hal" "$copy"
        # Skip only the GETPARAM(5) block. Keep the remaining capability
        # checks and clear USE_CROSS_DEVICE in virtgpu_bo_blob_flags.
        printf "$jump" | dd of="$copy" bs=1 seek="$param" conv=notrunc
        printf '\000' | dd of="$copy" bs=1 seek="$flag" conv=notrunc
        [ "$(sha256sum "$copy" | cut -d ' ' -f 1)" = "$after" ] || continue
        chmod 644 "$copy"
        mount --bind "$copy" "$hal"
    done
)
