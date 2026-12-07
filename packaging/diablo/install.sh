#!/bin/sh
# Installs Diablo on this CardputerZero. Run it on the device, as the user.
set -eu

here=$(cd "$(dirname "$0")" && pwd)
out=${1:-$(cd "$here/../.." && pwd)/out}

[ -x "$out/devilutionx" ] || {
	echo "run build.sh first" >&2
	exit 1
}

if ! dpkg -s libsdl2-2.0-0 >/dev/null 2>&1; then
	echo "libsdl2-2.0-0 is missing. The image has it; install it for sound." >&2
	exit 1
fi

sudo install -d /usr/lib/diablo-zero
sudo install -m 755 "$out/devilutionx" /usr/lib/diablo-zero/
sudo install -m 644 "$out/devilutionx.mpq" /usr/lib/diablo-zero/
sudo install -m 644 "$out/diablo.ini" /usr/lib/diablo-zero/
sudo install -m 755 "$out/diablo-zero" /usr/bin/diablo-zero

sudo install -d /usr/share/APPLaunch/applications /usr/share/APPLaunch/share/images
sudo install -m 644 "$out/diablo.desktop" \
	/usr/share/APPLaunch/applications/diablo.desktop
sudo install -m 644 "$out/diablo.png" \
	/usr/share/APPLaunch/share/images/diablo.png

if ! ls "$HOME/Games/Diablo"/*.mpq "$HOME/.local/share/gh0st-diablo"/*.mpq >/dev/null 2>&1; then
	echo
	echo "No game data yet. Copy DIABDAT.MPQ from a retail or GOG Diablo"
	echo "install to ~/Games/Diablo/ (see README.md), or the free"
	echo "shareware spawn.mpq."
fi

systemctl --user restart gh0st || true
echo "Installed. Diablo is on the home screen."
echo "On its first start, allow Direct keyboard (Always): it needs the keys"
echo "and the mouse. A mouse plugs into the USB-A port or pairs over"
echo "Bluetooth, in Settings > Bluetooth."
