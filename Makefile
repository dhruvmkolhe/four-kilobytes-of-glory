# CHIP-8 Emulator — Makefile
#
# Builds: chip8
# Requires: GCC, SDL2
#
# Usage:
#   make          — build the emulator
#   make clean    — remove build artifacts
#   make run ROM=roms/pong.ch8      — build and run a ROM
#   make debug ROM=roms/pong.ch8   — build and run with --debug
#
# SDL2 detection: uses sdl2-config if available, otherwise falls back
# to manually specified paths. Override SDL2_CFLAGS/SDL2_LIBS if needed.

CC      := gcc
TARGET  := chip8

SRCS    := main.c chip8.c display.c input.c debugger.c
OBJS    := $(SRCS:.c=.o)

# ── Compiler flags ───────────────────────────────────────────────────────
CFLAGS  := -Wall -Wextra -Wshadow -std=c11 -O2

# ── SDL2 flags ───────────────────────────────────────────────────────────
SDL2_CONFIG := $(shell which sdl2-config 2>/dev/null)

ifdef SDL2_CONFIG
    SDL2_CFLAGS := $(shell sdl2-config --cflags)
    SDL2_LIBS   := $(shell sdl2-config --libs)
else
    # Fallback: common Linux install paths
    SDL2_CFLAGS := -I/usr/include/SDL2 -D_REENTRANT
    SDL2_LIBS   := -lSDL2 -lm
endif

ALL_CFLAGS  := $(CFLAGS) $(SDL2_CFLAGS)
ALL_LDFLAGS := $(SDL2_LIBS)

# ── Default target ────────────────────────────────────────────────────────
.PHONY: all clean run debug

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(ALL_CFLAGS) -o $@ $^ $(ALL_LDFLAGS)
	@echo "Build successful: ./$(TARGET)"

%.o: %.c
	$(CC) $(ALL_CFLAGS) -c -o $@ $<

# ── Convenience targets ───────────────────────────────────────────────────
run: $(TARGET)
ifndef ROM
	$(error Please specify ROM=path/to/rom.ch8)
endif
	./$(TARGET) $(ROM)

debug: $(TARGET)
ifndef ROM
	$(error Please specify ROM=path/to/rom.ch8)
endif
	./$(TARGET) --debug $(ROM)

clean:
	rm -f $(OBJS) $(TARGET)
	@echo "Cleaned."

# ── Dependency tracking ───────────────────────────────────────────────────
main.o:     main.c chip8.h display.h input.h debugger.h
chip8.o:    chip8.c chip8.h
display.o:  display.c display.h chip8.h
input.o:    input.c input.h chip8.h
debugger.o: debugger.c debugger.h chip8.h
