#!/bin/bash
# The Linux / Steam Deck program for a package. In WSL (Ubuntu 22.04: an old glibc, so that it runs on SteamOS), from Windows:
#   MSYS_NO_PATHCONV=1 wsl -d Ubuntu-22.04 -- bash /mnt/<this folder>/tools/build_linux.sh
# Builds on WSL's own disk and leaves bin/linux/Evergreen (stripped) and bin/linux/symbols/Evergreen.debug; the physics suite
# runs with it. tools/pack.py makes the package.
set -e
SRC=$(cd "$(dirname "$0")/.." && pwd)
B=$HOME/build/evergreen-$(basename "$SRC" | tr 'A-Z' 'a-z')
mkdir -p "$B" "$SRC/bin/linux/symbols"
cd "$B"
cmake -S "$SRC" -B . -DCMAKE_BUILD_TYPE=Release > cfg.log 2>&1 && make -j"${JOBS:-6}" > make.log 2>&1 || { grep -n "error" cfg.log make.log | head -20; exit 1; }
grep -n "warning:" make.log | grep -v third_party | head -10 || true
strip -o "$SRC/bin/linux/Evergreen" Evergreen
objcopy --only-keep-debug Evergreen "$SRC/bin/linux/symbols/Evergreen.debug"
cd "$SRC"
T=$(mktemp -d)
EVERGREEN_SETTINGS_DIR=$T bin/linux/Evergreen --sim --check --suite physics | tail -1
rm -rf "$T"
bin/linux/Evergreen --version
