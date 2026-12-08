#!/bin/bash
# Builds KitLab-Installer.pkg (VST3 + AU + Standalone app) from the CMake build folder.
set -euo pipefail
cd "$(dirname "$0")/.."
VER="1.0.0"
rm -rf dist pkgroot pkgtmp
mkdir -p dist pkgtmp pkgroot/vst3 pkgroot/au pkgroot/app

VST3=$(find build -name "KitLab.vst3" -type d | head -1)
AU=$(find build -name "KitLab.component" -type d | head -1)
APP=$(find build -name "KitLab.app" -type d | head -1)
echo "Found: $VST3 | $AU | $APP"

cp -R "$VST3" pkgroot/vst3/
cp -R "$AU"   pkgroot/au/
cp -R "$APP"  pkgroot/app/

# ad-hoc signature (required for Apple Silicon to load the binaries)
for b in pkgroot/vst3/KitLab.vst3 pkgroot/au/KitLab.component pkgroot/app/KitLab.app; do
  codesign --force --deep -s - "$b"
done

pkgbuild --root pkgroot/vst3 --identifier com.kitlab.vst3 --version "$VER" --install-location /Library/Audio/Plug-Ins/VST3      pkgtmp/vst3.pkg
pkgbuild --root pkgroot/au   --identifier com.kitlab.au   --version "$VER" --install-location /Library/Audio/Plug-Ins/Components pkgtmp/au.pkg
pkgbuild --root pkgroot/app  --identifier com.kitlab.app  --version "$VER" --install-location /Applications                     pkgtmp/app.pkg

productbuild --package pkgtmp/vst3.pkg --package pkgtmp/au.pkg --package pkgtmp/app.pkg dist/KitLab-Installer.pkg

# fallback: plain zip with the three bundles
ditto -c -k --sequesterRsrc pkgroot dist/KitLab-manual-files.zip
ls -la dist
