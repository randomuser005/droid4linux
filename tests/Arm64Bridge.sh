#!/usr/bin/env bash
# Rebuild and verify the ARM64 guest hook against a local Bliss 16.9.7
# x86-64 translator. Never load the library or modify the input file.
set -euo pipefail
bridge=$(realpath "${1:?Provide the path to the original 64-bit libndk_translation.so}")
hook=$(dirname "$0")/../guest/arm64.sh
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
before=$(awk -F= '$1=="    before" {print $2}' "$hook")
after=$(awk -F= '$1=="    after" {print $2}' "$hook")
[[ $(sha256sum <"$bridge" | cut -d' ' -f1) == "$before" ]] || {
    echo 'Unrecognized translator build' >&2
    exit 1
}

# This is host x86-64 code inside the translator, never ARM application code.
as --64 -o "$work/jni.o" <<'ASM'
.text
    .set release_deque_blocks, . + (0x19d184 - 0x19d164)
    lea jni_tls_initialized(%rip), %rdi
    call emutls_get_address
    movb $0, (%rax)
    jmp release_deque_blocks
ASM
ld -Ttext=0x19d164 -e 0x19d164 --defsym jni_tls_initialized=0x2578d8 \
    --defsym emutls_get_address=0x22a8a0 \
    -o "$work/jni.elf" "$work/jni.o"
objcopy -O binary -j .text "$work/jni.elf" "$work/jni.bin"
printf '%b' "$(awk -F"'" '/^    printf / {print $2}' "$hook")" | cmp - "$work/jni.bin"
offset=$((0x19d164 - 0x1000))
grep -Fq "seek=$offset " "$hook"
cp "$bridge" "$work/bridge"
dd if="$work/jni.bin" of="$work/bridge" bs=1 seek="$offset" conv=notrunc status=none
[[ $(sha256sum <"$work/bridge" | cut -d' ' -f1) == "$after" ]]
echo 'ARM64 JNI hook verified'
