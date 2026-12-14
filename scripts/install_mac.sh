#!/bin/zsh
# Build (if needed) and install SNIPSNIP into the user's plugin folders on macOS.
set -e
cd "$(dirname "$0")/.."

if [ ! -d "build/SNIPSNIP_artefacts/Release/AU/SNIPSNIP.component" ]; then
    cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
    cmake --build build --target SNIPSNIP_AU SNIPSNIP_VST3 -j 10
fi

mkdir -p ~/Library/Audio/Plug-Ins/Components ~/Library/Audio/Plug-Ins/VST3

rm -rf ~/Library/Audio/Plug-Ins/Components/SNIPSNIP.component
rm -rf ~/Library/Audio/Plug-Ins/VST3/SNIPSNIP.vst3

cp -R "build/SNIPSNIP_artefacts/Release/AU/SNIPSNIP.component"   ~/Library/Audio/Plug-Ins/Components/
cp -R "build/SNIPSNIP_artefacts/Release/VST3/SNIPSNIP.vst3"     ~/Library/Audio/Plug-Ins/VST3/

echo "Installed:"
ls -d ~/Library/Audio/Plug-Ins/Components/SNIPSNIP.component
ls -d ~/Library/Audio/Plug-Ins/VST3/SNIPSNIP.vst3

echo
echo "Refreshing the component registrar..."
killall -9 AudioComponentRegistrar 2>/dev/null || true
sleep 1

echo "Validating the AU with auval..."
auval -v aufx Snip FlSt || true
