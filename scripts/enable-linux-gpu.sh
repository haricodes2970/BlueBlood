#!/bin/sh
# Enables the native Linux Wayland/X11 + Vulkan GPU renderer for Blood's `pkg/ui`.
# `pkg/ui/package.blood` probes `/usr/local/include/webgpu/{webgpu,wgpu}.h` via `__has_include`
# and links `/usr/local/lib/libwgpu_native.so` automatically (`-Wl,-rpath,/usr/local/lib`).
set -eu

STAGE="$HOME/.local/wgpu-native"
WGPU_URL="https://github.com/gfx-rs/wgpu-native/releases/download/v29.0.1.1/wgpu-linux-x86_64-release.zip"

if [ ! -f "$STAGE/include/webgpu/webgpu.h" ] || [ ! -f "$STAGE/lib/libwgpu_native.so" ]; then
    echo "Downloading wgpu-native v29.0.1.1 to $STAGE..."
    mkdir -p "$STAGE"
    curl -fsSL "$WGPU_URL" -o /tmp/wgpu-v29.zip
    unzip -oq /tmp/wgpu-v29.zip -d "$STAGE"
    rm -f /tmp/wgpu-v29.zip
fi

echo "Installing webgpu headers to /usr/local/include/webgpu and libwgpu_native.so to /usr/local/lib..."
sudo mkdir -p /usr/local/include /usr/local/lib
sudo cp -r "$STAGE/include/webgpu" /usr/local/include/
sudo cp "$STAGE/lib/libwgpu_native.so" /usr/local/lib/

ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
cd "$ROOT"
export PATH="$HOME/.blood/bin:$PATH"
echo "Rebuilding Blue Blood with BLOOD_OBJ_CACHE=0 so pkg/ui links libwgpu_native.so..."
BLOOD_OBJ_CACHE=0 blood build
echo "Done! Launch your native Linux browser window with: ./blue_blood"
