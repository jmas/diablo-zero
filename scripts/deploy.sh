#!/bin/bash
# Builds, copies and installs Diablo Zero on a device over SSH.
#   GH0ST_HOST=user@cardputer.local scripts/deploy.sh
set -eu

host=${GH0ST_HOST:?set GH0ST_HOST, for example user@192.168.8.126}
here=$(cd "$(dirname "$0")/.." && pwd)

"$here/build.sh"

scp -q -r "$here/out" "$host:/tmp/gh0st-diablo-out"
scp -q "$here/install.sh" "$host:/tmp/gh0st-diablo-install.sh"
ssh -t "$host" "set -e
	rm -rf /tmp/gh0st-diablo && mkdir -p /tmp/gh0st-diablo
	mv /tmp/gh0st-diablo-out /tmp/gh0st-diablo/out
	mv /tmp/gh0st-diablo-install.sh /tmp/gh0st-diablo/install.sh
	chmod +x /tmp/gh0st-diablo/install.sh
	cd /tmp/gh0st-diablo && ./install.sh"
