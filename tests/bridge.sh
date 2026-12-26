set -eu
mkdir -p build/bridge
for f in src/*.c; do
 [ "$f" != src/main.c ] || continue
 cc -Wall -Wextra -Werror -std=c11 -DDONUT_IOS=1 -Iinclude -c "$f" -o "build/bridge/$(basename "$f" .c).o"
done
swiftc -parse ios/*.swift
swiftc -Iinclude -import-objc-header ios/DoCode-Bridging-Header.h ios/Runner.swift tests/Bridge.swift build/bridge/*.o -o build/bridge/test
build/bridge/test
