#!/bin/sh
set -eu
mkdir -p ../PSP/GAME/ABYSS021 ../PSP/GAME/ABYSS16
make clean
make -j2
cp EBOOT.PBP ../PSP/GAME/ABYSS021/
make clean
make LCD16=1 -j2
cp EBOOT.PBP ../PSP/GAME/ABYSS16/
