#!/bin/bash
# Builds DevilutionX for the CardputerZero.
#
# Needs Docker. Runs in debian:trixie for arm64, the device's own base, so the
# binary links the SDL2 the image has.
# Output: out/, ready for install.sh.
set -eu

here=$(cd "$(dirname "$0")" && pwd)
out=${1:-$here/out}
work=${DIABLO_WORK:-$here/.work}
mkdir -p "$work" "$out"

# 1.5.5, the last release.
commit=7223eeac9e8274fbf665b4de86fda26d3b22c52f
repo=$work/devilutionX

if [ ! -d "$repo/.git" ]; then
	git init -q "$repo"
	git -C "$repo" remote add origin https://github.com/diasurgical/devilutionX.git
	git -C "$repo" fetch -q --depth 1 origin "$commit"
	git -C "$repo" checkout -q FETCH_HEAD
fi

patch=$here/port/0001-gh0st.patch
if git -C "$repo" apply --reverse --check "$patch" 2>/dev/null; then
	echo "patch already applied"
else
	git -C "$repo" apply "$patch"
fi

# The engine's own assets, fonts and menus, as the release builds them.
# Debian's smpq cannot write an archive on arm64 (StormLib asserts), so
# BUILD_ASSETS_MPQ stays off and the release's file ships instead.
release=devilutionx-linux-aarch64.tar.xz
url=https://github.com/diasurgical/DevilutionX/releases/download/1.5.5/$release
tar_sum=71f34342cd750dc6dec1effefa250e90a5fe0f127e79d4c9c66f4d07706c3442
mpq_sum=5981fed3f650e3bbc56783b7e9e3e7e41036fe210342459d592aea3ca8d67296

if [ ! -f "$work/devilutionx.mpq" ]; then
	if [ ! -f "$work/$release" ]; then
		curl -fsSL -o "$work/$release" "$url"
	fi
	echo "$tar_sum  $work/$release" | shasum -a 256 -c - >/dev/null
	tar xf "$work/$release" -C "$work" devilutionx.mpq
fi
echo "$mpq_sum  $work/devilutionx.mpq" | shasum -a 256 -c - >/dev/null

docker run --rm --platform linux/arm64 \
	-v "$work:/work" -v "$out:/out" \
	-w /work/devilutionX debian:trixie bash -lc '
	set -eu
	export DEBIAN_FRONTEND=noninteractive
	apt-get update -qq
	apt-get install -y -qq build-essential cmake ninja-build git ca-certificates \
		pkg-config libsdl2-dev libbz2-dev zlib1g-dev >/dev/null

	# SDL2 from the distro, the same 2.32 the image ships. SDL_image is not
	# on the device, so it builds from source and links in.
	cmake -S . -B /work/build -G Ninja \
		-DCMAKE_BUILD_TYPE=Release \
		-DTARGET_PLATFORM=gh0st \
		-DBUILD_ASSETS_MPQ=OFF \
		-DDEVILUTIONX_SYSTEM_SDL_IMAGE=OFF \
		-DBUILD_TESTING=OFF
	cmake --build /work/build -j"$(nproc)"

	strip /work/build/devilutionx
	cp /work/build/devilutionx /out/
'

cp "$work/devilutionx.mpq" "$out/devilutionx.mpq"
cp "$here/port/gh0st-diablo" "$out/gh0st-diablo"
cp "$here/port/diablo.desktop" "$out/diablo.desktop"
cp "$here/port/diablo.png" "$out/diablo.png"
cp "$here/port/diablo.ini" "$out/diablo.ini"
chmod 755 "$out/gh0st-diablo"

echo
echo "Built into $out"
echo "Install on the device with: $here/install.sh"
