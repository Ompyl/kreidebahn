#!/bin/bash
# Builds the Wii version on Windows with the devkitPro shell.
cd "$(dirname "$0")" || exit 1
/c/ProgramData/devkitpro/msys2/usr/bin/bash.exe -lc 'export DEVKITPRO=/opt/devkitpro DEVKITPPC=/opt/devkitpro/devkitPPC PATH=/opt/devkitpro/devkitPPC/bin:/opt/devkitpro/tools/bin:$PATH; cd "$(cygpath -u "'"$(pwd -W)"'")" && make -j12 '"$*"
