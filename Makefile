CC       ?= gcc
CFLAGS   ?= -O2 -Wall -Wextra -std=c11
GTKFLAGS := $(shell pkg-config --cflags libadwaita-1)
GTKLIBS  := $(shell pkg-config --libs libadwaita-1)
PREFIX   ?= /usr
DESTDIR  ?=

PKG      := acer-control-center
VER      := 1.2.0
APP_ID   := io.github.shrey457.AcerControlCenter

GUI_SRCS := src/common.c src/fan_backend.c src/kbd_backend.c src/battery_backend.c src/fan_ui.c src/kbd_ui.c src/battery_ui.c src/main.c
CLI_SRCS := src/common.c src/fan_backend.c src/kbd_backend.c src/battery_backend.c src/main.c
KDIR     ?= /lib/modules/$(shell uname -r)/build

.PHONY: all gui gui-cli fan-cli modules strip install clean

all: gui fan-control

gui: $(GUI_SRCS) src/app.h
	$(CC) $(CFLAGS) $(GUI_SRCS) -o acer-control-center $(GTKFLAGS) $(GTKLIBS) -lm

gui-cli: $(CLI_SRCS) src/app.h
	$(CC) $(CFLAGS) -DCLI_ONLY $(CLI_SRCS) -o acer-control-center-ctl -lm

fan-control: src/fan_cli.c
	$(CC) $(CFLAGS) src/fan_cli.c -o fan-control -lm

fan-cli: fan-control

modules:
	$(MAKE) -C $(KDIR) M=$(CURDIR)/src/kernel modules

strip:
	@for bin in acer-control-center acer-control-center-ctl fan-control; do \
		if [ -f "$$bin" ]; then strip "$$bin" 2>/dev/null || true; fi; \
	done

install: all
	install -d "$(DESTDIR)$(PREFIX)/bin"
	install -m 755 acer-control-center "$(DESTDIR)$(PREFIX)/bin/acer-control-center"
	install -m 755 fan-control "$(DESTDIR)$(PREFIX)/bin/fan-control"

	install -d "$(DESTDIR)$(PREFIX)/share/applications"
	install -m 644 $(APP_ID).desktop "$(DESTDIR)$(PREFIX)/share/applications/$(APP_ID).desktop"

	install -d "$(DESTDIR)$(PREFIX)/share/metainfo"
	install -m 644 $(APP_ID).metainfo.xml "$(DESTDIR)$(PREFIX)/share/metainfo/$(APP_ID).metainfo.xml"

	install -d "$(DESTDIR)$(PREFIX)/share/icons/hicolor/scalable/apps"
	install -d "$(DESTDIR)$(PREFIX)/share/icons/hicolor/scalable/status"
	install -m 644 assets/acer-control-center.svg "$(DESTDIR)$(PREFIX)/share/icons/hicolor/scalable/apps/$(APP_ID).svg"
	ln -sf $(APP_ID).svg "$(DESTDIR)$(PREFIX)/share/icons/hicolor/scalable/apps/acer-control-center.svg"
	install -m 644 assets/acer-control-center-symbolic.svg "$(DESTDIR)$(PREFIX)/share/icons/hicolor/scalable/status/acer-control-center-symbolic.svg"

	install -d "$(DESTDIR)/lib/udev/rules.d"
	install -m 644 packaging/99-clevo-backlight.rules "$(DESTDIR)/lib/udev/rules.d/99-clevo-backlight.rules"

	install -d "$(DESTDIR)/etc/modprobe.d"
	install -m 644 packaging/tuxedo_keyboard.conf "$(DESTDIR)/etc/modprobe.d/tuxedo_keyboard.conf"

	install -d "$(DESTDIR)/etc/modules-load.d"
	printf "clevo_acpi\nclevo_wmi\ntuxedo_keyboard\ntuxedo_io\nuniwill_wmi\n" > "$(DESTDIR)/etc/modules-load.d/$(PKG).conf"
	chmod 644 "$(DESTDIR)/etc/modules-load.d/$(PKG).conf"

	install -d "$(DESTDIR)$(PREFIX)/src/$(PKG)-$(VER)/tuxedo_io"
	install -m 644 packaging/dkms.conf "$(DESTDIR)$(PREFIX)/src/$(PKG)-$(VER)/dkms.conf"
	install -m 644 src/kernel/Makefile "$(DESTDIR)$(PREFIX)/src/$(PKG)-$(VER)/Makefile"
	install -m 644 src/kernel/*.c src/kernel/*.h "$(DESTDIR)$(PREFIX)/src/$(PKG)-$(VER)/"
	install -m 644 src/kernel/tuxedo_io/*.c src/kernel/tuxedo_io/*.h "$(DESTDIR)$(PREFIX)/src/$(PKG)-$(VER)/tuxedo_io/"

clean:
	rm -f acer-control-center acer-control-center-ctl fan-control
	$(MAKE) -C $(KDIR) M=$(CURDIR)/src/kernel clean >/dev/null 2>&1 || true
	find src/kernel -type f \( -name '*.o' -o -name '*.ko' -o -name '*.mod' -o -name '*.mod.c' -o -name '.*.cmd' -o -name 'Module.symvers' -o -name 'modules.order' \) -delete
	rm -rf src/kernel/.tmp_versions src/kernel/tuxedo_io/.tmp_versions
