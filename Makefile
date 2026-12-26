CC ?= cc
CFLAGS ?= -O2 -g
CPPFLAGS += -Iinclude -Isrc
WARN = -std=c11 -Wall -Wextra -Wpedantic
FRONT = src/lexer.c src/parser.c
COMPILER = $(FRONT) src/compiler.c src/bytecode.c
LIB = $(filter-out src/main.c,$(wildcard src/*.c))
OBJS = $(LIB:src/%.c=build/%.o)
.PHONY: all clean test
all: donut docode build/libdocode.a
build:
	mkdir -p build
build/%.o: src/%.c $(wildcard src/*.h include/*.h) | build
	$(CC) $(CPPFLAGS) $(WARN) $(CFLAGS) -c $< -o $@
build/libdocode.a: $(OBJS)
	ar rcs $@ $^
donut docode: build/main.o build/libdocode.a
	$(CC) $(CFLAGS) $^ -lm -o $@
build/frontend: tests/frontend.c $(FRONT) src/core.h | build
	$(CC) $(CPPFLAGS) $(WARN) $(CFLAGS) $< $(FRONT) -o $@
build/compiler: tests/compiler.c $(COMPILER) src/code.h | build
	$(CC) $(CPPFLAGS) $(WARN) $(CFLAGS) $< $(COMPILER) -o $@
test: all build/frontend build/compiler
	sh tests/spec.sh
	build/frontend <examples/hello.do
	build/compiler <examples/hello.do
	sh tests/vm.sh
	sh tests/edge.sh
	sh tests/stdlib.sh
	sh tests/http.sh
clean:
	rm -rf build donut docode
