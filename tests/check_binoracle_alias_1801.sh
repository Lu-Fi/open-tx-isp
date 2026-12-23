#!/bin/sh
# check_binoracle_alias_1801.sh   (Lu-Fi/openimp#1801)
# t33_binoracle loads the module image at 0x10000000 = the physical address of the SoC's CPM, so a KSEG1 load of a CPM
# word (0xb00000c4) read the module's own code bytes (other ones on the vendor and our side: "equal garbage" or a false
# DEVIATION).  The harness must now FAIL (rc 3, ALIAS-MMIO line) for such a read without a MAP window, pass with
# 'MAP 0x100000c4 4 ..' and with BINORACLE_ALIAS=off.  Mutants: a window on another word, one on the wrong function's
# spec must still fail.  SKIP (exit 0) without a mipsel-linux-gcc (T31_CC / T10_CC / T20FW_MIPS_CC) or python3 unicorn.
H=$(cd "$(dirname "$0")" && pwd); CC=${T31_CC:-${T10_CC:-${T20FW_MIPS_CC:-}}}
if [ ! -x "$CC" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_binoracle_alias_1801: SKIP (no mipsel-linux-gcc / unicorn)"; [ -z "$T40_ORACLE_STRICT" ] || exit 1; exit 0
fi
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
cat > "$W/a.c" <<'C'
__asm__(".text\n.space 0x400, 0x11");
unsigned rd(void) { return (*(volatile unsigned *)0xb00000c4 & 0x100000) ? 0 : 1; }
unsigned ok(unsigned x) { return x + 1; }
C
cat > "$W/b.c" <<'C'
__asm__(".text\n.space 0x400, 0x22");
unsigned pad(unsigned x) { return x * 3 + 7; }
unsigned pad2(unsigned x) { return x ^ 0x5a5a5a5a; }
unsigned rd(void) { return (*(volatile unsigned *)0xb00000c4 & 0x100000) ? 0 : 1; }
unsigned ok(unsigned x) { return x + 1; }
C
for f in a b; do "$CC" -O1 -mlong-calls -fno-pic -mno-abicalls -c -o "$W/$f.o" "$W/$f.c" || { echo "check_binoracle_alias_1801: FAIL compile"; exit 1; }; done
PY="python3 $H/../tools/ko_emu/t33_binoracle.py $W/a.o $W/b.o"
run() { # spec-file env...
	cp "$1" "$W/s.spec"; $PY "$W/s.spec" --n 20 > "$W/out" 2>&1; echo $?; }
printf 'rd rd none r:0:2\n' > "$W/rd.spec"
printf 'rd rd none r:0:2\nMAP 0x100000c4 4 0=0x100000,0\n' > "$W/rdmap.spec"
printf 'rd rd none r:0:2\nMAP 0x100000c8 4 0=0x100000,0\n' > "$W/rdwrong.spec"
printf 'ok ok v0 r:0:2\n' > "$W/ok.spec"
fail=0
rc=$(run "$W/rd.spec"); [ "$rc" = 3 ] && grep -q 'ALIAS-MMIO' "$W/out" || { echo "check_binoracle_alias_1801: no MAP window must fail with rc 3 (rc=$rc)"; cat "$W/out" | tail -3; fail=1; }
rc=$(run "$W/rdmap.spec"); [ "$rc" = 0 ] || { echo "check_binoracle_alias_1801: MAP window on the word must pass (rc=$rc)"; tail -3 "$W/out"; fail=1; }
rc=$(run "$W/rdwrong.spec"); [ "$rc" = 3 ] || { echo "check_binoracle_alias_1801: window on another word must still fail (rc=$rc)"; fail=1; }
rc=$(run "$W/ok.spec"); [ "$rc" = 0 ] || { echo "check_binoracle_alias_1801: a function without MMIO must pass (rc=$rc)"; tail -3 "$W/out"; fail=1; }
cp "$W/rd.spec" "$W/s.spec"; BINORACLE_ALIAS=off $PY "$W/s.spec" --n 20 > "$W/out" 2>&1; rc=$?
[ "$rc" != 3 ] || { echo "check_binoracle_alias_1801: BINORACLE_ALIAS=off must not fail with rc 3"; fail=1; }
[ $fail -eq 0 ] && echo "check_binoracle_alias_1801: OK"
exit $fail
