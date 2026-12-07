#!/bin/sh
# Builds the diablo-zero .deb from the engine output.
#
#   make-deb.sh OUT_DIR DEB_DIR VERSION
#
# OUT_DIR is what build.sh wrote (devilutionx, devilutionx.mpq, diablo-zero).
set -eu

here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
out=${1:-$root/out}
debd=${2:-$root/build}
ver=${3:-1.0.0}
ver=${ver#v}

[ -x "$out/devilutionx" ] || {
	echo "run build.sh first: $out/devilutionx is missing" >&2
	exit 1
}

stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT

install -d "$stage/DEBIAN" \
	"$stage/usr/lib/diablo-zero" \
	"$stage/usr/bin" \
	"$stage/usr/share/APPLaunch/applications" \
	"$stage/usr/share/APPLaunch/share/images" \
	"$stage/usr/share/doc/diablo-zero"

install -m 755 "$out/devilutionx" "$stage/usr/lib/diablo-zero/"
install -m 644 "$out/devilutionx.mpq" "$stage/usr/lib/diablo-zero/"
install -m 644 "$here/diablo.ini" "$stage/usr/lib/diablo-zero/"
install -m 755 "$here/diablo-zero" "$stage/usr/bin/diablo-zero"
install -m 644 "$here/diablo.desktop" "$stage/usr/share/APPLaunch/applications/"
install -m 644 "$here/diablo-256.png" "$stage/usr/share/APPLaunch/share/images/diablo.png"
install -m 644 "$root/README.md" "$stage/usr/share/doc/diablo-zero/"
install -m 644 "$root/LICENSE" "$stage/usr/share/doc/diablo-zero/"

cat > "$stage/usr/share/doc/diablo-zero/copyright" <<'EOF'
Format: https://www.debian.org/doc/packaging-manuals/copyright-format/1.0/
Upstream-Name: Diablo Zero
Source: https://github.com/jmas/diablo-zero

Files: diabolox*
Copyright: 2026 jmas
License: Sustainable-Use-1.0
 The port: the platform files, the launcher and the UI patches that make
 DevilutionX fit the Cardputer Zero panel. The licence text is in
 /usr/share/doc/diablo-zero/LICENSE.

Files: devilutionx*
Copyright: DevilutionX contributors
License: Sustainable-Use-1.0
 DevilutionX 1.5.5, https://github.com/diasurgical/devilutionX, built
 with the patch in this package. devilutionx.mpq holds the engine's own
 fonts and menu art, from the same release.

Comment: The game data is not part of this package. DIABDAT.MPQ is
 Blizzard's and has to be copied by the user.
EOF

size=$(du -sk --exclude=DEBIAN "$stage" | cut -f1)
cat > "$stage/DEBIAN/control" <<EOF
Package: diablo-zero
Version: $ver
Architecture: arm64
Maintainer: jmas <jmas@users.noreply.github.com>
Installed-Size: $size
Depends: libc6, libsdl2-2.0-0, zlib1g, libbz2-1.0
Section: games
Priority: optional
Homepage: https://github.com/jmas/diablo-zero
Description: Diablo Zero: Diablo on the Cardputer Zero panel
 DevilutionX on the Cardputer Zero's 320x170 panel. The game draws
 640x340, exactly half the panel, so the text stays sharp. The mouse
 walks and fights, the keys open the inventory and the character
 sheet, and the frame goes straight to the panel with no GPU.
 .
 The app ships no game data. Put DIABDAT.MPQ (retail, GOG or Steam)
 in ~/Games/Diablo, or the free shareware spawn.mpq. On the first
 start allow Direct keyboard, so the game can read the keys and mice.
 .
 DevilutionX is under the Sustainable Use License. Diablo's data is
 Blizzard's and is not included.
EOF

mkdir -p "$debd"
deb="$debd/diablo-zero_${ver}_arm64.deb"
dpkg-deb --root-owner-group -Zxz --build "$stage" "$deb" >/dev/null
echo "$deb"
