#!/usr/bin/env bash
# Run this from the pixi exec environment containing the locally built ANGLE package.
set -euo pipefail
src_dir="$(cd "$(dirname "$0")" && pwd)"
prefix="${CONDA_PREFIX:?pixi exec environment missing CONDA_PREFIX}"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cd "$tmp"

protocol="$prefix/share/wayland-protocols/stable/xdg-shell/xdg-shell.xml"
"$prefix/bin/wayland-scanner" client-header "$protocol" xdg-shell-client-protocol.h
"$prefix/bin/wayland-scanner" private-code "$protocol" xdg-shell-protocol.c
cc -std=c11 -I. -I"$prefix/include/angle" -I"$prefix/include" \
    "$src_dir/wayland-wsi.c" xdg-shell-protocol.c \
    -L"$prefix/lib" -Wl,-rpath,"$prefix/lib" -Wl,-rpath-link,"$prefix/lib" \
    -lEGL_angle -lGLESv2_angle -lwayland-client -lwayland-egl -o wayland-wsi
export VK_DRIVER_FILES="$prefix/share/vulkan/icd.d/lvp_icd.x86_64.json"
test -f "$VK_DRIVER_FILES"
timeout -k 5s 60s ./wayland-wsi
