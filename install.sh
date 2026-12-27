#!/bin/sh
# One-step install. Run as your normal user: ./install.sh
set -e
cd "$(dirname "$0")"
[ "$(id -u)" != 0 ] || { echo "Please run this without sudo."; exit 1; }
for tool in cc make systemctl sudo; do
    command -v "$tool" >/dev/null || { echo "Please install '$tool' first."; exit 1; }
done
if ! grep -qis '00000416:00008001' /sys/class/hidraw/*/device/uevent; then
    echo "Note: no supported display (USB 0416:8001) was found. Installing anyway."
fi
make
if ! cmp -s 71-cooler-display.rules /etc/udev/rules.d/71-cooler-display.rules; then
    echo "Your password is needed once, to allow access to the display."
    sudo make install-udev
fi
make install
echo
echo "Done. Open 'Cooler Display' from your app menu to change what it shows."
