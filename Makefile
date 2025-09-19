# Compila com MSYS2 ou Linux
CC=gcc
CFLAGS=-std=c99 -O2 -Wall -Wextra -Werror -pedantic -Wvla -Iinc
AR=ar
ARFLAGS=rcs

LIBOBJ=lib/iso.o lib/mq_estados.o lib/logs.o
BINOBJ=src/main.o

all: libpos.a pos_demo

libpos.a: $(LIBOBJ)
	$(AR) $(ARFLAGS) $@ $^

pos_demo: $(BINOBJ) $(LIBOBJ)
	$(CC) $(CFLAGS) $(BINOBJ) $(LIBOBJ) -o $@

lib/%.o: lib/%.c inc/pos.h
	$(CC) $(CFLAGS) -c $< -o $@

src/%.o: src/%.c inc/pos.h
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	$(RM) -f $(LIBOBJ) $(BINOBJ) libpos.a pos_demo pos_demo.exe pos.log

test: all
	bash tst/smoke.sh ./pos_demo
