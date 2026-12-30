#!/usr/bin/env bash
set -euo pipefail

REPO_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BIN_PATH="$REPO_DIR/blue_blood"
ICON_SRC="$REPO_DIR/assets/blueblood.svg"

ICON_DIR="$HOME/.local/share/icons/hicolor/scalable/apps"
APP_DIR="$HOME/.local/share/applications"
DESKTOP_FILE="$APP_DIR/blueblood.desktop"

mkdir -p "$ICON_DIR" "$APP_DIR"
cp "$ICON_SRC" "$ICON_DIR/blueblood.svg"

cat > "$DESKTOP_FILE" <<EOF
[Desktop Entry]
Version=1.0
Type=Application
Name=BlueBlood Browser
GenericName=Web Browser
Comment=Ultra-low-memory Hybrid Blood + WebKitGTK Linux Web Browser
Exec=$BIN_PATH %u
Icon=$ICON_DIR/blueblood.svg
Terminal=false
StartupNotify=true
StartupWMClass=blueblood
Categories=Network;WebBrowser;
MimeType=text/html;text/xml;application/xhtml+xml;x-scheme-handler/http;x-scheme-handler/https;
Keywords=web;browser;internet;blood;blueblood;
Actions=lite;youtube;

[Desktop Action lite]
Name=Launch Pure-Blood Lite Mode (Zero-JS)
Exec=$BIN_PATH --lite

[Desktop Action youtube]
Name=Open YouTube in BlueBlood
Exec=$BIN_PATH https://www.youtube.com
EOF

chmod 644 "$DESKTOP_FILE"

if command -v desktop-file-validate >/dev/null 2>&1; then
    desktop-file-validate "$DESKTOP_FILE"
fi
if command -v update-desktop-database >/dev/null 2>&1; then
    update-desktop-database "$APP_DIR" || true
fi
if command -v gtk-update-icon-cache >/dev/null 2>&1; then
    gtk-update-icon-cache -f -t "$HOME/.local/share/icons/hicolor" >/dev/null 2>&1 || true
fi

echo "Installed BlueBlood Browser menu shortcut:"
echo "  Desktop entry : $DESKTOP_FILE"
echo "  BBB SVG icon  : $ICON_DIR/blueblood.svg"
echo "  Executable    : $BIN_PATH"
