CC = cc
CFLAGS = -std=c11 -Wall -Wextra -Wpedantic -Werror -g
SOURCES = $(wildcard src/*.c)
.PHONY: all run
all: build/integration_demo
build/integration_demo: $(SOURCES) $(wildcard src/*.h)
	mkdir -p build
	$(CC) $(CFLAGS) $(SOURCES) -o $@
run: all
	./build/integration_demo ../member_c/manifest_development.txt solar energy
