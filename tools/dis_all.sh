#!/bin/bash
# Desensambla Carrion.exe entero en el disco de WSL (~/carr). Todo lo generado deriva del juego: nunca al repo.
set -e
EXE="/mnt/c/Program Files (x86)/Steam/steamapps/common/Carrion/Carrion.exe"
mkdir -p ~/carr && cd ~/carr
cp "$EXE" carrion.exe
sha256sum carrion.exe
objdump -h carrion.exe | grep -E "^\s+[0-9]+ "
time objdump -d -M intel --no-show-raw-insn carrion.exe > dis_all.txt
wc -l dis_all.txt
ls -la dis_all.txt
