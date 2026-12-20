#!/bin/sh
# check_t40_lockpath_1564.sh [--mutate]   (openimp #1564, follows #1529)
# tools/t40_lockpath.py (CFG scan: a spin-lock call that can reach a return or a second lock without its unlock) on
# OUR T40 object and on the stock tx-isp-t40.ko: every function that is PATH in ours must be PATH in stock too
# (stock returns with the lock held on some error paths; the lock wrapper __private_spin_lock_irqsave returns
# locked by design).  Inputs: T40_OEM_KO and T40_RECOVERED_O (or T40_KBUILD_CMD: built here with
# t40_recovered_o.sh), objdump next to T40_CC or the Kbuild compiler; host defaults: oracle_local_defaults.sh.
# Else SKIP (T40_ORACLE_STRICT=1: fail).  --mutate: a lock-leaking and a balanced test function compiled with
# the same compiler must give PATH / OK, and the gate must fail when the leaking one is added to ours.
cd "$(dirname "$0")" || exit 2
. ./oracle_local_defaults.sh
T=$(mktemp -d "${TMPDIR:-/tmp}/t40lp.XXXXXX"); trap 'rm -f $T/*; rmdir $T' EXIT
skip() { echo "check_t40_lockpath_1564: SKIP ($1)"; [ -z "$T40_ORACLE_STRICT" ] || exit 1; exit 0; }
CC=${T40_CC:-}
if [ -z "$CC" ] && [ -r "${T40_KBUILD_CMD:-}" ]; then
	CC=$(head -1 "$T40_KBUILD_CMD" | sed 's/^cmd_[^:]*:= //' | awk '{print $1}')
	[ -x "$CC" ] || CC=$(cd "$(dirname "$T40_KBUILD_CMD")/../../../.." && pwd)/per-package/open-tx-isp/host/bin/$(basename "$CC")
fi
OD=${CC%gcc}objdump
[ -r "${T40_OEM_KO:-}" ] || skip "T40_OEM_KO missing"
[ -x "$OD" ] || skip "no mipsel objdump (T40_CC / T40_KBUILD_CMD)"
O=${T40_RECOVERED_O:-}
if [ -z "$O" ] && [ "$1" != "--mutate" ]; then
	[ -r "${T40_KBUILD_CMD:-}" ] || skip "T40_RECOVERED_O / T40_KBUILD_CMD missing"
	sh ./t40_recovered_o.sh $T/ours.o > $T/build.log 2>&1 || { echo "FAIL: T40 object does not build"; tail -5 $T/build.log; exit 1; }
	O=$T/ours.o
fi
python3 ../tools/t40_lockpath.py "$OD" "$T40_OEM_KO" > $T/stock.txt || { echo "FAIL: lockpath on the stock ko"; exit 1; }
gate() { # $1 = ours lockpath output: print the functions PATH in ours but not in stock
	awk 'NR==FNR { if ($2 == "PATH") s[$1] = 1; next } $2 == "PATH" && !($1 in s) { print }' $T/stock.txt "$1"; }
if [ "$1" = "--mutate" ]; then
	cat > $T/m.c <<'EOF'
extern unsigned long _raw_spin_lock_irqsave(void *l);
extern void _raw_spin_unlock_irqrestore(void *l, unsigned long f);
extern int lp_busy(void);
int lp_mut_leak(void *l) { unsigned long f = _raw_spin_lock_irqsave(l); if (lp_busy()) return -16; _raw_spin_unlock_irqrestore(l, f); return 0; }
int lp_mut_ok(void *l) { unsigned long f = _raw_spin_lock_irqsave(l); int r = lp_busy(); _raw_spin_unlock_irqrestore(l, f); return r; }
EOF
	"$CC" -Os -G 0 -mno-abicalls -fno-pic -mlong-calls -ffunction-sections -c -o $T/m.o $T/m.c || { echo "FAIL: mutant does not build"; exit 1; }
	python3 ../tools/t40_lockpath.py "$OD" $T/m.o > $T/m.txt
	grep -q '^lp_mut_leak PATH' $T/m.txt || { echo "FAIL: lock leak not found"; cat $T/m.txt; exit 1; }
	grep -q '^lp_mut_ok OK' $T/m.txt || { echo "FAIL: balanced function reported"; cat $T/m.txt; exit 1; }
	[ -n "$(gate $T/m.txt)" ] || { echo "FAIL: gate passes a lock leak"; exit 1; }
	echo "check_t40_lockpath_1564: 3/3 mutations killed"; exit 0
fi
python3 ../tools/t40_lockpath.py "$OD" "$O" > $T/ours.txt || { echo "FAIL: lockpath on our object"; exit 1; }
n=$(grep -c . $T/ours.txt)
[ "$n" -ge 20 ] || { echo "FAIL: only $n locking functions in our object (scan broken?)"; exit 1; }
bad=$(gate $T/ours.txt)
[ -z "$bad" ] || { echo "FAIL: lock-held exit beyond stock:"; echo "$bad"; exit 1; }
echo "check_t40_lockpath_1564: OK ($n locking functions, $(grep -c ' PATH' $T/ours.txt) PATH all also PATH in stock)"
