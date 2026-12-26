VERSION = 1.3
PREFIX ?= /usr/local
BINDIR ?= $(PREFIX)/bin
DOCDIR ?= $(PREFIX)/share/doc/archiv
LIBDIR ?= $(PREFIX)/lib
INCLUDEDIR ?= $(PREFIX)/include
CC ?= cc
CFLAGS ?= -O2 -Wall -Wextra

all: archiv

archiv: archiv.c
	$(CC) -std=c11 $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@ $<


lib: libarchiv.a libarchiv.so

libarchiv.o: libarchiv.c libarchiv.h
	$(CC) -std=c11 $(CPPFLAGS) $(CFLAGS) -fPIC -c -o $@ $<

libarchiv.a: libarchiv.o
	$(AR) rcs $@ $<

libarchiv.so: libarchiv.o
	$(CC) $(LDFLAGS) -shared -Wl,-soname,libarchiv.so -o $@ $<

example: archiv_example

archiv_example: examples/libarchiv_example.c libarchiv.a libarchiv.h
	$(CC) -std=c11 $(CPPFLAGS) -I. $(CFLAGS) $(LDFLAGS) -o $@ examples/libarchiv_example.c libarchiv.a

test-lib: test_libarchiv
	LD_LIBRARY_PATH=. ./test_libarchiv

test_libarchiv: tests/test_libarchiv.c libarchiv.so libarchiv.h
	$(CC) -std=c11 $(CPPFLAGS) -I. $(CFLAGS) $(LDFLAGS) -o $@ tests/test_libarchiv.c -L. -larchiv -Wl,-rpath,'$$ORIGIN'

check: archiv lib test-lib
	./archiv --version
	./archiv -P | head -n 2
	tmp=$$(mktemp -d); ./archiv "$$tmp/teste.txt"; test -f "$$tmp/teste.txt"; rm -rf "$$tmp"
test: check

install: archiv lib
	install -Dm755 archiv $(DESTDIR)$(BINDIR)/archiv
	install -Dm644 README.md $(DESTDIR)$(DOCDIR)/README.md
	install -Dm644 libarchiv.a $(DESTDIR)$(LIBDIR)/libarchiv.a
	install -Dm755 libarchiv.so $(DESTDIR)$(LIBDIR)/libarchiv.so
	install -Dm644 libarchiv.h $(DESTDIR)$(INCLUDEDIR)/libarchiv.h
	install -Dm644 LICENSE $(DESTDIR)$(DOCDIR)/LICENSE

uninstall:
	rm -f $(DESTDIR)$(BINDIR)/archiv $(DESTDIR)$(DOCDIR)/README.md $(DESTDIR)$(DOCDIR)/LICENSE
	rm -f $(DESTDIR)$(LIBDIR)/libarchiv.a $(DESTDIR)$(LIBDIR)/libarchiv.so $(DESTDIR)$(INCLUDEDIR)/libarchiv.h

clean:
	rm -f archiv libarchiv.o libarchiv.a libarchiv.so archiv_example test_libarchiv

.PHONY: all lib example test-lib check test install uninstall clean
