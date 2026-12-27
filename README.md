# cooler-display

A tiny Linux program that shows your CPU temperature on a Thermalright cooler's
3-digit display. It is a lightweight alternative to the Windows-only TRCC
software for people who only want the numbers.

- One small C program with no dependencies beyond the C library, plus an optional settings window
- Under 1 MB of RAM and about 0.06% of one CPU thread when showing CPU temperature (measured on a Ryzen 5 7600)
- Runs as a sandboxed user service with no network access
- Only writes to the display; it does not control fans or pumps

## Supported hardware

| | |
|---|---|
| Display | USB ID `0416:8001`, 3-digit layout (model byte 3, "AX120 Digital" type) |
| CPU temperature | AMD, through the `k10temp` driver |
| GPU values (optional) | NVIDIA, through the driver's `libnvidia-ml` |

Developed on one PC running Bazzite (Fedora). Other Thermalright displays share the same USB
ID but use a different layout, so they will show the wrong segments. Intel CPUs
are not supported yet.

Check your USB ID with `lsusb | grep 0416:8001`.

## Install

You need `git`, `gcc`, `make` and systemd. Then run these as your normal user:

```sh
git clone https://github.com/asouilah/cooler-display.git
cd cooler-display
./install.sh
```

It asks for your password once, to allow access to the display. After that it
starts by itself every time you log in. Close any other program that controls
the display first.

## Change what it shows

Open **Cooler Display** from your app menu. You can turn the display on or off
and pick the values, color and brightness. Changes apply right away.

![Settings window](screenshot.png)

The window needs Python 3 with GTK 4 and libadwaita (1.4 or newer), which
many desktops already include. It only runs while it is open. The display
works without it.

## Options without the window

Create `~/.config/cooler-display.conf` with one line:

```
OPTIONS="-c FFFFFF -b 60 -s c"
```

| Option | Meaning | Default |
|---|---|---|
| `-c RRGGBB` | color | `FFFFFF` |
| `-b 0-100` | brightness in percent | `60` |
| `-s LETTERS` | values to show in turn: `c` CPU temp, `C` CPU use, `g` GPU temp, `G` GPU use | `cCgG` |
| `-t SECONDS` | time per value, 2 or more | `4` |
| `-n` | print the values and exit, without using the display | |

Then run `systemctl --user restart cooler-display`. The service shows CPU
temperature only until you change it. Showing GPU values loads the NVIDIA
library and uses about 23 MB of RAM.

## Uninstall

```sh
make uninstall
sudo rm /etc/udev/rules.d/71-cooler-display.rules
```

## Credits

The USB protocol and LED layout were learned from
[thermalright-trcc-linux](https://github.com/Lexonight1/thermalright-trcc-linux)
(GPL-3.0), which supports many more models and features.

This is an unofficial project, not affiliated with or endorsed by Thermalright.

## License

GPL-3.0-or-later. See [LICENSE](LICENSE).
