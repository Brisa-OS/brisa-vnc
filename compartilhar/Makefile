ESTACAO ?= ../../../buildroot-ext/package/comum
PKG_CONFIG ?= pkg-config
override CFLAGS += -std=gnu99 -O2 -Wall -Wno-format-truncation -I$(ESTACAO) $(shell $(PKG_CONFIG) --cflags cairo cairo-xlib x11)
LIBS = $(shell $(PKG_CONFIG) --libs cairo cairo-xlib x11) -lm
vnc-servidor: vnc-servidor.c
	$(CC) $(CFLAGS) -o $@ vnc-servidor.c $(LIBS) $(LDFLAGS)
clean:
	rm -f vnc-servidor
