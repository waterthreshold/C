CC      := aarch64-linux-gnu-gcc
CFLAGS  ?= -Wall -Wextra -Werror -O2 -std=gnu11
LDFLAGS ?=

TARGET   = potd
SRCS     = main.c ntp_util.c
OBJS     = $(SRCS:.c=.o)

PREFIX  ?= /usr/local
BINDIR   = $(PREFIX)/bin
LINKS    = potctl potval setmac setNtpSrv

.PHONY: all install uninstall clean

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS) $(LDFLAGS)

%.o: %.c ntp_util.h
	$(CC) $(CFLAGS) -c $< -o $@

install: $(TARGET)
	install -d $(DESTDIR)$(BINDIR)
	install -m 0755 $(TARGET) $(DESTDIR)$(BINDIR)/$(TARGET)
	for lnk in $(LINKS); do \
		ln -sf $(TARGET) $(DESTDIR)$(BINDIR)/$$lnk; \
	done

uninstall:
	rm -f $(DESTDIR)$(BINDIR)/$(TARGET)
	for lnk in $(LINKS); do \
		rm -f $(DESTDIR)$(BINDIR)/$$lnk; \
	done

clean:
	rm -f $(OBJS) $(TARGET)