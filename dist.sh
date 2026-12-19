#!/bin/bash
# Clean release build, ready to copy to the SD card.
cd "$(dirname "$0")" || exit 1
rm -rf build && bash build.sh || exit 1
mkdir -p dist/apps/kreidebahn && cp build/boot.dol meta/meta.xml meta/icon.png dist/apps/kreidebahn/
mkdir -p dist/symbols && cp build/boot.elf "dist/symbols/$(sed -n 's/.*<version>\(.*\)<.*/\1/p' meta/meta.xml).elf" # to look up the addresses of a crash
sha256sum dist/apps/kreidebahn/boot.dol
