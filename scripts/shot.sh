#!/bin/sh
# Reads the panel and writes a PNG of it, over SSH.
#   GH0ST_HOST=user@device scripts/shot.sh out.png
set -eu

host=${GH0ST_HOST:?set GH0ST_HOST, for example user@192.168.8.126}
out=${1:-shot.png}
here=$(cd "$(dirname "$0")" && pwd)
tmp=$(mktemp -t gh0st-panel)

# 320 x 170 x 2 bytes, row after row.
ssh "$host" 'dd if=/dev/fb_lcd bs=108800 count=1 2>/dev/null' > "$tmp"
python3 "$here/panel-png.py" "$tmp" "$out"
rm -f "$tmp"
echo "$out"
