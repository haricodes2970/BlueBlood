#!/usr/bin/env bash
set -euo pipefail

REPO_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BIN_PATH="$REPO_DIR/blue_blood"
TARGET_DIR="$HOME/.local/bin"
TARGET_LINK="$TARGET_DIR/blueblood"

mkdir -p "$TARGET_DIR"
ln -sf "$BIN_PATH" "$TARGET_LINK"

echo "Installed global CLI symlink:"
echo "  $TARGET_LINK -> $BIN_PATH"
echo "Test with: blueblood --version"
