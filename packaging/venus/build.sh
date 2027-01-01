#!/usr/bin/env bash
# Build a private, matched renderer and server. No system files are installed.
set -euo pipefail
cd "$(dirname "$0")/../.."
root="$PWD/build/venus"
mkdir -p "$root"
archive="$root/virglrenderer-1.3.0.tar.gz"
if [[ ! -f "$archive" ]]; then
    curl --fail --location --proto '=https' --proto-redir '=https' --retry 2 \
        https://gitlab.freedesktop.org/virgl/virglrenderer/-/archive/1.3.0/virglrenderer-1.3.0.tar.gz \
        -o "$archive"
fi
echo "56170f8caa1bb642a2624b649e3bcca095ec2834814e5c308efc8a85a709e4ce  $archive" | sha256sum --check
work=$(mktemp -d "$root/build-XXXXXX")
trap 'rm -rf -- "$work"' EXIT
tar -xzf "$archive" --strip-components=1 -C "$work"
patch -d "$work" -p1 <packaging/venus/renderer.patch
cp packaging/venus/presentation.{c,h} "$work/src/vrend/"
meson setup "$work/out" "$work" --buildtype=release -Dvenus=true -Drender-server-worker=process \
    -Dtests=false -Dvalgrind=false
ninja -C "$work/out" -j6
install -m644 "$work/out/src/libvirglrenderer.so.1" "$root/"
install -m755 "$work/out/server/virgl_render_server" "$root/"
strip --strip-unneeded "$root"/{libvirglrenderer.so.1,virgl_render_server}
cp "$work/COPYING" "$root/"
