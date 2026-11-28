CC ?= cc
PKG_CONFIG ?= pkg-config
CFLAGS ?= -O2
CFLAGS += -std=c17 -Wall -Wextra -Wpedantic

.PHONY: all check clean
all: tate

tate: main.o game.o render.o
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS) $(shell $(PKG_CONFIG) --libs x11) -lm

main.o: CPPFLAGS += $(shell $(PKG_CONFIG) --cflags x11)
main.o game.o render.o check.o: game.h

tate-check: check.o game.o render.o
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS) -lm

check: tate-check
	./tate-check

clean:
	rm -f tate tate-check *.o
