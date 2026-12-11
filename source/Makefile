# Build LMPlayer from source against your system's SDL2.
#   Debian/Ubuntu/Mint: sudo apt install build-essential libsdl2-dev
#   Fedora:             sudo dnf install gcc make SDL2-devel
#   Arch:               sudo pacman -S base-devel sdl2
# then: make && ./lmplayer
CC ?= cc
CFLAGS ?= -O2
CFLAGS += -std=gnu11 -w -Isrc -Ivendor/miniaudio -Ivendor/stb $(shell pkg-config --cflags sdl2)
LDLIBS = $(shell pkg-config --libs sdl2) -lm -ldl -lpthread
SRC = src/main.c src/media.c src/skin.c src/audio.c src/impl.c

lmplayer: $(SRC) src/rp.h src/default_skin.h
	$(CC) $(CFLAGS) -o $@ $(SRC) $(LDLIBS)

# Regenerate the built-in skins (needs Python 3 + Pillow): make skins
skins:
	python3 tools/gen_skins.py ../skins

clean:
	rm -f lmplayer
.PHONY: clean skins
