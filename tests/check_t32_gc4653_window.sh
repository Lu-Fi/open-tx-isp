#!/bin/sh
# check_t32_gc4653_window.sh [sensor-src/t32/gc4653.c] [--mutate]   (Lu-Fi/openimp#2577)
# The gc4653 soft reset keeps 0x0347 / 0x0a73.  A start without flip after a mirror session must therefore write
# every register of the flip function that has a value per mode, with the value of the unflipped mode.  The test
# replays the start (init list, then the lists sensor_write_init adds) on a register file left by each flip mode
# and compares it with the unflipped window; red on the old source (0x0347 stays 3 = one Bayer row off).
d=$(dirname "$0"); f=$d/../sensor-src/t32/gc4653.c; mut=
for a; do case "$a" in --mutate) mut=--mutate;; *) f=$a;; esac; done
exec python3 -I "$d/t32_gc4653_window.py" "$f" $mut
