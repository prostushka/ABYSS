#!/bin/sh
set -eu
cd "$(dirname "$0")"
mkdir -p ../PSP/GAME/ABYSS03
make clean
make -j2
cp EBOOT.PBP ../PSP/GAME/ABYSS03/
