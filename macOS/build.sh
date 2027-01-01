#!/bin/sh
set -eu
cd "$(dirname "$0")"
app=build/BrightLite.app
mkdir -p "$app/Contents/MacOS"
clang -fobjc-arc Tests.m -framework Foundation -framework IOKit -o build/tests
build/tests
cp Info.plist "$app/Contents/"
clang -Wall -O2 -arch arm64 -mmacosx-version-min=13.0 -fobjc-arc BrightLite.m \
    -framework Cocoa -framework IOKit -o "$app/Contents/MacOS/BrightLite"
codesign --force --sign - "$app"
codesign --verify --strict "$app"
