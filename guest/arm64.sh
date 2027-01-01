# Bliss OS 16.9.7, x86_64 Native Bridge 0.2.3 only.
# Late AttachCurrentThread calls during pthread cleanup need fresh JNIEnv
# tables after the C++ thread-local destructors have run.
(
    set -e
    bridge=/android/system/lib64/libndk_translation.so
    copy=/tmp/d4l-arm64.so
    before=0d0f67c91ff8be400fe45116c85b8aef2bd226413842c2c20a8eaec122822662
    after=70e06564955e8ed498240dd418bf12169a338f4ac041c13249c900612e4ebc97
    [ -f "$bridge" ] || exit 0
    [ "$(sha256sum "$bridge" | cut -d ' ' -f 1)" = "$before" ] || exit 0
    cp "$bridge" "$copy"
    # In ~__deque_base<JNIEnv> replace the unused start-index adjustment
    # with a reset of the JNIEnv TLS initialization flag. Both tree
    # destructors and the deque block release still run normally.
    printf '\110\215\075\155\247\013\000\350\060\327\010\000\306\000\000\353\017' |
        dd of="$copy" bs=1 seek=1687908 conv=notrunc
    [ "$(sha256sum "$copy" | cut -d ' ' -f 1)" = "$after" ] || exit 0
    chmod 644 "$copy"
    mount --bind "$copy" "$bridge"
)
