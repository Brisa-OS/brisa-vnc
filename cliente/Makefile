ESTACAO ?= ../../../buildroot-ext/package/comum
PKG_CONFIG ?= pkg-config
override CFLAGS += -std=gnu99 -O2 -Wall -Wno-format-truncation -I$(ESTACAO) $(shell $(PKG_CONFIG) --cflags cairo cairo-xlib x11 libvncclient)
LIBS = $(shell $(PKG_CONFIG) --libs cairo cairo-xlib x11 libvncclient) -lm
vnc: vnc.c
	$(CC) $(CFLAGS) -o $@ vnc.c $(LIBS) $(LDFLAGS)
clean:
	rm -f vnc
