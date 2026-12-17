#!/bin/bash
# Clean release build, ready to copy to the SD card.
cd "$(dirname "$0")" || exit 1
rm -rf build && bash build.sh || exit 1
mkdir -p dist/apps/kreidebahn && cp build/boot.dol meta/meta.xml meta/icon.png dist/apps/kreidebahn/
sha256sum dist/apps/kreidebahn/boot.dol
