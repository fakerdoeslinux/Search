CC ?= cc
CFLAGS ?= -O2 -g
WARNINGS = -Wall -Wextra -Wno-unused-parameter -Wno-deprecated-declarations
PACKAGES = gtk+-3.0 webkit2gtk-4.1 json-glib-1.0 libsecret-1
CPPFLAGS += $(shell pkg-config --cflags $(PACKAGES))
LDLIBS += $(shell pkg-config --libs $(PACKAGES))
SOURCES = src/main.c src/ui.c src/web.c src/config.c
OBJECTS = $(SOURCES:.c=.o)
PREFIX ?= /usr
DESTDIR ?=

all: search-browser

search-browser: $(OBJECTS)
	$(CC) $(CFLAGS) $(WARNINGS) -o $@ $^ $(LDLIBS)

%.o: %.c src/browser.h src/gtkcompat.h
	$(CC) $(CFLAGS) $(WARNINGS) $(CPPFLAGS) -c -o $@ $<

install: search-browser
	install -Dm755 search-browser $(DESTDIR)$(PREFIX)/bin/search-browser
	install -Dm644 data/io.github.fakerdoeslinux.SearchLinux.desktop $(DESTDIR)$(PREFIX)/share/applications/io.github.fakerdoeslinux.SearchLinux.desktop
	install -Dm644 data/search.svg $(DESTDIR)$(PREFIX)/share/icons/hicolor/scalable/apps/io.github.fakerdoeslinux.SearchLinux.svg
	install -Dm644 data/io.github.fakerdoeslinux.SearchLinux.metainfo.xml $(DESTDIR)$(PREFIX)/share/metainfo/io.github.fakerdoeslinux.SearchLinux.metainfo.xml

clean:
	rm -f $(OBJECTS) search-browser

.PHONY: all install clean
