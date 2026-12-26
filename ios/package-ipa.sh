#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build
work=$(mktemp -d "$PWD/build/iphoneos.XXXXXX")
trap 'rm -rf "$work"' EXIT

xcodebuild -project ios/DoCode.xcodeproj -scheme DoCode \
  -configuration Release -destination 'generic/platform=iOS' \
  -derivedDataPath "$work/DerivedData" CODE_SIGNING_ALLOWED=NO build

mkdir "$work/Payload"
app="$work/Payload/DoCode.app"
ditto "$work/DerivedData/Build/Products/Release-iphoneos/DoCode.app" "$app"
plutil -lint "$app/Info.plist"
test "$(plutil -extract DTPlatformName raw -o - "$app/Info.plist")" = iphoneos
test -f "$app/hello.do"
xcrun lipo "$app/DoCode" -verify_arch arm64
xcrun vtool -show-build "$app/DoCode"
(cd "$work" && /usr/bin/zip -qry DoCode.ipa Payload)
unzip -tq "$work/DoCode.ipa"
mv "$work/DoCode.ipa" build/DoCode.ipa
(cd build && shasum -a 256 DoCode.ipa | tee DoCode.ipa.sha256)
