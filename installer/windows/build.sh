#!/bin/bash
# Baut unter Linux Plugin und Installer für Windows. Braucht g++-mingw-w64-x86-64 und nsis.
set -euo pipefail
cd "$(dirname "$0")/../.."
export CC=x86_64-w64-mingw32-gcc-posix CXX=x86_64-w64-mingw32-g++-posix AR=x86_64-w64-mingw32-ar PKG_CONFIG=false WINDOWS=true
export LDFLAGS="-static -static-libgcc -static-libstdc++"
make -j"$(nproc)" vst3
x86_64-w64-mingw32-strip bin/Kaskade.vst3/Contents/x86_64-win/Kaskade.vst3
mkdir -p dist
makensis -V2 -DVERSION="$(cat kaskade-version.txt)" installer/windows/kaskade.nsi
