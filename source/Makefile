# Build LMPlayer from source against your system's SDL2.
#   Debian/Ubuntu/Mint: sudo apt install build-essential libsdl2-dev
#   Fedora:             sudo dnf install gcc make SDL2-devel
#   Arch:               sudo pacman -S base-devel sdl2
# then: make && ./lmplayer
# libdbus (media keys) and libX11 are loaded at runtime when present; no -dev packages needed for them.
CC ?= cc
CFLAGS ?= -O2
CFLAGS += -std=gnu11 -w -Isrc -Ivendor/miniaudio -Ivendor/stb $(shell pkg-config --cflags sdl2)
LDLIBS = $(shell pkg-config --libs sdl2) -lm -ldl -lpthread
SRC = src/main.c src/media.c src/skin.c src/audio.c src/mkeys.c src/impl.c
SKINPACK ?= skins.pack

lmplayer: $(SRC) src/rp.h $(SKINPACK)
	$(CC) $(CFLAGS) -DSKINPACK='"$(SKINPACK)"' -o $@ $(SRC) $(LDLIBS)

# Redraw the built-in skins and rebuild skins.pack (needs Python 3, Pillow and cairocffi): make skins
skins:
	mkdir -p skins && python3 tools/gen_hd.py skins && python3 tools/mkpack.py skins $(SKINPACK)

clean:
	rm -f lmplayer
.PHONY: clean skins
