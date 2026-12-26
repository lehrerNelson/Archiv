VERSION = 1.3
PREFIX ?= /usr/local
BINDIR ?= $(PREFIX)/bin
DOCDIR ?= $(PREFIX)/share/doc/archiv
CC ?= cc
CFLAGS ?= -O2 -Wall -Wextra

all: archiv

archiv: archiv.c
	$(CC) -std=c11 $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@ $<

check: archiv
	./archiv --version
	./archiv -P | head -n 2
	tmp=$$(mktemp -d); ./archiv "$$tmp/teste.txt"; test -f "$$tmp/teste.txt"; rm -rf "$$tmp"
test: check

install: archiv
	install -Dm755 archiv $(DESTDIR)$(BINDIR)/archiv
	install -Dm644 README.md $(DESTDIR)$(DOCDIR)/README.md
	install -Dm644 LICENSE $(DESTDIR)$(DOCDIR)/LICENSE

uninstall:
	rm -f $(DESTDIR)$(BINDIR)/archiv $(DESTDIR)$(DOCDIR)/README.md $(DESTDIR)$(DOCDIR)/LICENSE

clean:
	rm -f archiv

.PHONY: all check test install uninstall clean
