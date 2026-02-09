PREFIX = /home/yeyito/.local

CC = gcc
CFLAGS = -O2 -Wall -Wextra
LDFLAGS = -lX11

all: lock-keyboard-daemon

lock-keyboard-daemon: lock-keyboard-daemon.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

install: all
	mkdir -p $(PREFIX)/bin
	cp -f lock-keyboard-daemon $(PREFIX)/bin/
	cp -f lock-keyboard $(PREFIX)/bin/
	chmod 755 $(PREFIX)/bin/lock-keyboard-daemon
	chmod 755 $(PREFIX)/bin/lock-keyboard

uninstall:
	rm -f $(PREFIX)/bin/lock-keyboard-daemon
	rm -f $(PREFIX)/bin/lock-keyboard

clean:
	rm -f lock-keyboard-daemon

.PHONY: all install uninstall clean
