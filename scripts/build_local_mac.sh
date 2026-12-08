#!/bin/bash
# Only if you have Xcode + CMake on your Mac: builds and installs for the current user.
set -euo pipefail
cd "$(dirname "$0")/.."
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 4
mkdir -p ~/Library/Audio/Plug-Ins/VST3 ~/Library/Audio/Plug-Ins/Components
cp -R "$(find build -name KitLab.vst3 -type d | head -1)"      ~/Library/Audio/Plug-Ins/VST3/
cp -R "$(find build -name KitLab.component -type d | head -1)" ~/Library/Audio/Plug-Ins/Components/
echo "Done. In FL Studio: Options > Manage plugins > Find installed plugins."
