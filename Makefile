CC ?= cc
PKG_CONFIG ?= pkg-config
CFLAGS ?= -O2
# override: CFLAGS given on the command line (as packagers do) keeps these.
override CFLAGS += -std=c17 -Wall -Wextra -Wpedantic

.PHONY: all check clean
all: tate

tate: main.o game.o levels.o render.o
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS) $(shell $(PKG_CONFIG) --libs x11 xext) -lm

main.o: override CPPFLAGS += $(shell $(PKG_CONFIG) --cflags x11 xext)
main.o game.o levels.o render.o check.o: game.h

tate-check: check.o game.o levels.o render.o
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS) -lm

check: tate-check
	./tate-check

clean:
	rm -f tate tate-check *.o
