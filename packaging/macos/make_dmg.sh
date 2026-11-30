#!/bin/bash
# Usage: make_dmg.sh <install-prefix-containing "NI Editor.app"> <version>
set -euo pipefail
PREFIX="$1"; VERSION="$2"
APP="$PREFIX/NI Editor.app"
macdeployqt "$APP" -always-overwrite
codesign --force --deep --sign - "$APP"   # ad-hoc signature (no Apple developer account)
hdiutil create -volname "NI Editor" -srcfolder "$APP" -ov -format UDZO "NI-Editor-$VERSION-arm64.dmg"
