CC ?= cc
PKG_CONFIG ?= pkg-config
CFLAGS ?= -O2
CFLAGS += -std=c11 -Wall -Wextra -pedantic
CPPFLAGS += $(shell $(PKG_CONFIG) --cflags libcurl)
LDLIBS += $(shell $(PKG_CONFIG) --libs libcurl) -lcjson

PREFIX ?= /usr/local
BINDIR = $(PREFIX)/bin
OBJS = deepseek.o cli.o config.o api.o response.o util.o

all: deepseek

deepseek: $(OBJS)
	$(CC) $(LDFLAGS) -o $@ $(OBJS) $(LDLIBS)

deepseek.o: deepseek.c api.h cli.h config.h response.h util.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ deepseek.c

cli.o: cli.c cli.h util.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ cli.c

config.o: config.c config.h util.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ config.c

api.o: api.c api.h util.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ api.c

response.o: response.c response.h util.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ response.c

util.o: util.c util.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ util.c

install: deepseek
	install -Dm755 deepseek $(DESTDIR)$(BINDIR)/deepseek

uninstall:
	rm -f $(DESTDIR)$(BINDIR)/deepseek

clean:
	rm -f deepseek $(OBJS)

.PHONY: all clean install uninstall
