CC ?= gcc
CFLAGS ?= -O2 -Wall -Wextra

PREFIX ?= /usr/local
SBINDIR ?= $(PREFIX)/sbin
UDEVDIR ?= /etc/udev/rules.d
MODPROBEDIR ?= /etc/modprobe.d
SYSTEMDDIR ?= /etc/systemd/system
BUILDDIR ?= build

BINS := $(BUILDDIR)/kp20d-init $(BUILDDIR)/kp20d-keepalive

.PHONY: all clean install uninstall

all: $(BINS)

$(BUILDDIR):
	mkdir -p $(BUILDDIR)

$(BUILDDIR)/kp20d-init: src/kp20d-init.c | $(BUILDDIR)
	$(CC) $(CFLAGS) -o $@ $<

$(BUILDDIR)/kp20d-keepalive: src/kp20d-keepalive.c | $(BUILDDIR)
	$(CC) $(CFLAGS) -o $@ $<

install: all
	install -Dm0755 $(BUILDDIR)/kp20d-init $(DESTDIR)$(SBINDIR)/kp20d-init
	install -Dm0755 $(BUILDDIR)/kp20d-keepalive $(DESTDIR)$(SBINDIR)/kp20d-keepalive
	install -Dm0755 src/kp20d-stick-range $(DESTDIR)$(SBINDIR)/kp20d-stick-range
	install -Dm0644 udev/71-beitong-kp20d.rules $(DESTDIR)$(UDEVDIR)/71-beitong-kp20d.rules
	install -Dm0644 modprobe/beitong-kp20d.conf $(DESTDIR)$(MODPROBEDIR)/beitong-kp20d.conf
	install -Dm0644 systemd/kp20d-keepalive@.service $(DESTDIR)$(SYSTEMDDIR)/kp20d-keepalive@.service
ifeq ($(DESTDIR),)
	systemctl daemon-reload
	udevadm control --reload-rules
	@echo ""
	@echo "Installed kp20d-linux successfully."
	@echo "Note: Replug your controller/dongle for udev rules to take effect."
	@echo "Note: For the usbhid modprobe quirk (20dd:5159), reboot or reload usbhid (and update initramfs if usbhid is built into initramfs)."
endif

uninstall:
ifeq ($(DESTDIR),)
	-systemctl stop 'kp20d-keepalive@*.service' 2>/dev/null || true
endif
	rm -f $(DESTDIR)$(SBINDIR)/kp20d-init
	rm -f $(DESTDIR)$(SBINDIR)/kp20d-keepalive
	rm -f $(DESTDIR)$(SBINDIR)/kp20d-stick-range
	rm -f $(DESTDIR)$(UDEVDIR)/71-beitong-kp20d.rules
	rm -f $(DESTDIR)$(MODPROBEDIR)/beitong-kp20d.conf
	rm -f $(DESTDIR)$(SYSTEMDDIR)/kp20d-keepalive@.service
ifeq ($(DESTDIR),)
	systemctl daemon-reload
	udevadm control --reload-rules
	@echo "Uninstalled kp20d-linux."
endif

clean:
	rm -rf $(BUILDDIR)
