#!/bin/bash
# Baut auf einem Mac Plugin und Installer (Intel und Apple Silicon). Braucht die Xcode Command Line Tools.
# Optional: SIGN_APP="Developer ID Application: …" und SIGN_PKG="Developer ID Installer: …"
set -euo pipefail
cd "$(dirname "$0")/../.."
A="-arch x86_64 -arch arm64 -mmacosx-version-min=10.15"
CFLAGS="$A" CXXFLAGS="$A" LDFLAGS="$A" make -j"$(sysctl -n hw.ncpu)" NOOPT=true vst3
V=$(cat kaskade-version.txt)
P=bin/Kaskade.vst3/Contents/Info.plist
plutil -replace CFBundleIdentifier -string kaskade.synth.vst3 "$P"
plutil -replace CFBundleVersion -string "$V" "$P"
plutil -replace CFBundleShortVersionString -string "$V" "$P"
lipo bin/Kaskade.vst3/Contents/MacOS/Kaskade -verify_arch x86_64 arm64
if [ -n "${SIGN_APP:-}" ]; then codesign --force --options runtime --timestamp -s "$SIGN_APP" bin/Kaskade.vst3
else codesign --force -s - bin/Kaskade.vst3; fi
codesign --verify --strict bin/Kaskade.vst3
rm -rf build/pkg && mkdir -p build/pkg dist && cp -R bin/Kaskade.vst3 build/pkg/
# Ohne diese Einstellung würde macOS ein verschobenes Plugin am alten Ort aktualisieren
pkgbuild --analyze --root build/pkg build/components.plist
# (führt pkgbuild das Plugin nicht als Bundle, kann es auch nicht verschoben werden)
/usr/libexec/PlistBuddy -c "Set :0:BundleIsRelocatable false" build/components.plist 2>/dev/null || true
pkgbuild --root build/pkg --component-plist build/components.plist --identifier kaskade.synth.vst3 --version "$V" \
  --install-location "/Library/Audio/Plug-Ins/VST3" ${SIGN_PKG:+--sign "$SIGN_PKG"} "dist/Kaskade-$V-macOS.pkg"
pkgutil --payload-files "dist/Kaskade-$V-macOS.pkg"
