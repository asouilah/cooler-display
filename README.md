# cooler-display

A tiny Linux program that shows your CPU temperature on a Thermalright cooler's
3-digit display. It is a lightweight alternative to the Windows-only TRCC
software for people who only want the numbers.

- One small C file with no dependencies beyond the C library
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

You need `gcc`, `make` and systemd.

```sh
make
sudo make install-udev   # lets your user access the display
make install             # installs and starts the service, without sudo
```

Close any other program that controls the display first.

## Options

Edit the `ExecStart` line in `~/.config/systemd/user/cooler-display.service`:

| Option | Meaning | Default |
|---|---|---|
| `-c RRGGBB` | color | `FFFFFF` |
| `-b 0-100` | brightness in percent | `60` |
| `-s LETTERS` | values to show in turn: `c` CPU temp, `C` CPU use, `g` GPU temp, `G` GPU use | `cCgG` |
| `-t SECONDS` | time per value, 2 or more | `4` |
| `-n` | print the values and exit, without using the display | |

The included service uses `-s c`, so it shows CPU temperature only. Showing GPU
values loads the NVIDIA library and uses about 23 MB of RAM.

Apply changes with:

```sh
systemctl --user daemon-reload
systemctl --user restart cooler-display
```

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
