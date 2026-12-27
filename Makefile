CFLAGS ?= -O2 -fstack-protector-strong -D_FORTIFY_SOURCE=3
CFLAGS += -Wall -Wextra
BIN = $(HOME)/.local/bin
UNIT = $(HOME)/.config/systemd/user
APPS = $(HOME)/.local/share/applications
DESKTOP = io.github.asouilah.CoolerDisplay.desktop

cooler-display: cooler-display.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

# Run as your normal user, not with sudo
install: cooler-display
	install -Dm755 cooler-display $(BIN)/cooler-display
	install -Dm644 cooler-display.service $(UNIT)/cooler-display.service
	install -Dm755 cooler-display-settings $(BIN)/cooler-display-settings
	mkdir -p $(APPS)
	sed "s|@BIN@|$(BIN)|" $(DESKTOP) > $(APPS)/$(DESKTOP)
	systemctl --user daemon-reload
	systemctl --user enable cooler-display.service
	systemctl --user restart cooler-display.service

# The only step that needs sudo
install-udev:
	install -Dm644 71-cooler-display.rules /etc/udev/rules.d/71-cooler-display.rules
	udevadm control --reload
	udevadm trigger --subsystem-match=hidraw --action=change

uninstall:
	-systemctl --user disable --now cooler-display.service
	rm -f $(BIN)/cooler-display $(BIN)/cooler-display-settings
	rm -f $(UNIT)/cooler-display.service $(APPS)/$(DESKTOP) $(HOME)/.config/cooler-display.conf
	systemctl --user daemon-reload
	@echo "To remove the udev rule: sudo rm /etc/udev/rules.d/71-cooler-display.rules"

clean:
	rm -f cooler-display

.PHONY: install install-udev uninstall clean
