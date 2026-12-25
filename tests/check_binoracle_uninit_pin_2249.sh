#!/bin/sh
# check_binoracle_uninit_pin_2249.sh (openimp #2249): tools/ko_emu/t33_binoracle.py zeroes ONLY the frame words of
# tools/ko_emu/binoracle_uninit_pins.tsv at the entry of the vendor function. A stand-in vendor module (binoracle_pin_2249/
# vendor.S, named tx-isp-t21.ko) reads frame word 188 of Tiziano_defog_fpga uninitialised after dirty() left 0x5a5a there:
# unpinned (BINORACLE_UNINIT_PIN=off) the vendor run must still differ from ours (return 0), pinned it must be equal; the same
# read at another offset (vendor_off.S, word 184) must stay a mismatch with the pin on (no general allow).
H=$(cd "$(dirname "$0")" && pwd); CC=${T33_CC:-${T40_CC:-}}
if [ ! -x "$CC" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_binoracle_uninit_pin_2249: SKIP (T33_CC / T40_CC / python3 unicorn+pyelftools missing)"; [ -z "$T40_ORACLE_STRICT" ] || exit 1; exit 0
fi
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
PY="python3 $H/../tools/ko_emu/t33_binoracle.py"; D=$H/binoracle_pin_2249; f=0
mkdir -p "$W/a" "$W/b"
"$CC" -c -march=mips32r2 -msoft-float -mno-abicalls -fno-pic -G0 "$D/vendor.S" -o "$W/a/tx-isp-t21.ko" || { echo "check_binoracle_uninit_pin_2249: FAIL build"; exit 1; }
sed 's/188(\$sp)/184($sp)/' "$D/vendor.S" > "$W/off.S"
"$CC" -c -march=mips32r2 -msoft-float -mno-abicalls -fno-pic -G0 "$W/off.S" -o "$W/b/tx-isp-t21.ko" || { echo "check_binoracle_uninit_pin_2249: FAIL build"; exit 1; }
sh "$H/t33_binoracle/build_emu.sh" "$CC" "$D/ours.c" "$W/ok.o" || { echo "check_binoracle_uninit_pin_2249: FAIL build ours"; exit 1; }
printf 'dirty bo_dirty v0\nTiziano_defog_fpga bo_Tiziano_defog_fpga v0\n' > "$W/spec"
BINORACLE_UNINIT_PIN=off $PY "$W/a/tx-isp-t21.ko" "$W/ok.o" "$W/spec" --n 20 > "$W/off.out" 2>&1
grep -q '^Tiziano_defog_fpga: 20 cases, 20 mismatches' "$W/off.out" || { echo "FAIL: unpinned vendor run does not differ (harness no longer shows the stock uninit read)"; f=1; }
$PY "$W/a/tx-isp-t21.ko" "$W/ok.o" "$W/spec" --n 20 > "$W/on.out" 2>&1
grep -q '^t33_binoracle: 40 cases, 0 mismatches' "$W/on.out" || { echo "FAIL: pinned vendor run is not equal"; tail -3 "$W/on.out"; f=1; }
$PY "$W/b/tx-isp-t21.ko" "$W/ok.o" "$W/spec" --n 20 > "$W/b.out" 2>&1
grep -q '^Tiziano_defog_fpga: 20 cases, 20 mismatches' "$W/b.out" || { echo "FAIL: the pin also hid a read of another frame word (184)"; f=1; }
[ $f = 0 ] || exit 1
echo "check_binoracle_uninit_pin_2249: PASS (unpinned differs, pinned equal, other word still differs)"
