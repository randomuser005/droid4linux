#!/bin/bash
set -eu
cd "$(dirname "$0")"
sdk=$(realpath "${1:-../build/tools}")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
javac --release 8 -cp "$sdk/android.jar" -d "$tmp" TouchBridge.java FileBridge.java
java -cp "$sdk/r8.jar" com.android.tools.r8.D8 --min-api 23 --lib "$sdk/android.jar" --output "$tmp" "$tmp"/*.class
cp "$tmp/classes.dex" TouchBridge.dex
