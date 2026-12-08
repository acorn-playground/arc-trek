SDK ?= ../gccsdk-apcs26/install
ARC_CC = $(SDK)/bin/gcc
ARC_AS = $(SDK)/bin/arm-riscos-aof/3_4/as
ARC_LD = $(SDK)/bin/drlink
CFLAGS_ARC = -mcpu=arm2 -mapcs-26 -mno-apcs-stack-check -mlibscl -msoft-float -Os -fno-common -ffreestanding -Wall -Wextra -std=gnu99
ICONS = assets/!Sprites assets/!Sprites22
SHARED = build/platform.o build/sampler.o build/game.o build/audio.o build/save.o build/runtime.o

all: ArcTrek-A3000.adf ArcTrek-A5000-VGA.adf

build:
	mkdir -p build

build/%.o: src/%.s | build
	$(ARC_AS) -apcs26 -soft-float -target ARM2 -o $@ $<

build/%.o: src/%.c src/game.h src/display.h | build
	$(ARC_CC) $(CFLAGS_ARC) -c $< -o $@

build/vga-%.o: src/%.c src/game.h src/display.h | build
	$(ARC_CC) $(CFLAGS_ARC) -DVGA -c $< -o $@

build/Classic: $(SHARED) build/display.o build/bridge.o
	$(ARC_LD) -aif -o $@ $^ -symbols build/classic.sym -map > build/classic.map

build/VGA: $(SHARED) build/vga-display.o build/vga-bridge.o
	$(ARC_LD) -aif -o $@ $^ -symbols build/vga.sym -map > build/vga.map

ArcTrek-A3000.adf: build/Classic assets/ClassicArt assets/Sounds $(ICONS) tools/disc.py
	python3 tools/disc.py A3000 $< $@

ArcTrek-A5000-VGA.adf: build/VGA assets/VGAArt assets/Sounds $(ICONS) tools/disc.py
	python3 tools/disc.py A5000 $< $@

test: build/rules-test
	./build/rules-test

build/rules-test: tests/rules.c src/game.c src/game.h | build
	$(CC) -std=c99 -Wall -Wextra -fno-builtin -Isrc tests/rules.c src/game.c -o $@

.PHONY: all test
