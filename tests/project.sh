set -eu
pbx=ios/DoCode.xcodeproj/project.pbxproj
plutil -lint -- ios/Info.plist "$pbx"
for f in src/*.c ios/*.swift; do
 [ "$f" != src/main.c ] || continue
 grep -Fq "$(basename "$f")" "$pbx"
done
grep -q DONUT_IOS=1 "$pbx"
grep -q dev.kkkik.donut.source ios/Info.plist
grep -q '<string>do</string>' ios/Info.plist
test -f ios/Assets.xcassets/AppIcon.appiconset/AppIcon.png
sh tests/bridge.sh
# A valid plist can still contain conflicting Xcode object IDs.
awk '/^[0-9A-F]+ = / { if (++seen[$1] > 1) {print "Duplicate ID", $1; exit 1} }' "$pbx"
grep -Eo '[A-F0-9]{24}' "$pbx" | sort -u | while read -r id; do
 grep -q "^$id = " "$pbx" || { echo "Unresolved $id"; exit 1; }
done
