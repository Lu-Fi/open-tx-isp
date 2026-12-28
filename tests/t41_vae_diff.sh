#!/bin/bash
# Differential host test of the generated T41 vendor AE (see
# t41_vae/vae_diff_harness.c): reference = git ref (default HEAD~0 files of
# REF, e.g. origin/next) vs the working tree.  Prints "t41_vae_diff: IDENTICAL"
# when every per-step digest matches.
#   t41_vae_diff.sh [REF] [SEEDS] [STEPS]
set -e
HERE=$(cd "$(dirname "$0")" && pwd); REPO=$HERE/..; REF=${1:-origin/next}; N=${2:-200}; S=${3:-8}
# Retired 2026-12-16 (openimp #539): every AE function is readable C now (tools/t41_vae/c_functions.txt), so both sides
# of this fuzz would be the same stubs.  A test that compares nothing must not report IDENTICAL: it only says so and
# exits 0.  It runs again as soon as tx_isp_t41_vae_gen.inc has a register-form body.  It never covered the defog
# file (defog: tests/t41_dfg_host.sh and tools/ko_emu/oracle_t41_dfg_c.py / oracle_t41_vae_direct_1480.py --defog) and
# says that too: retired for the defog when tx_isp_t41_dfg_gen.inc has no register-form body either (2026-12-16, all
# 30 defog functions are C), else how many defog bodies this test does not look at.
if ! grep -q '^u64 noinline vae_' $REPO/driver/t41/tx_isp_t41_vae_gen.inc; then
	echo "t41_vae_diff: retired: no register-form AE left, see tools/ko_emu/oracle_t41_ae_c.py"
	nd=$(grep -c '^u64 noinline vae_' $REPO/driver/t41/tx_isp_t41_dfg_gen.inc || true)
	if [ "$nd" = 0 ]; then
		echo "t41_vae_diff: retired for the defog too: no register-form defog left, see tools/ko_emu/oracle_t41_dfg_c.py"
	else
		echo "t41_vae_diff: NOT COVERED: $nd register-form defog bodies (this test never compared the defog file)"
	fi
	exit 0
fi
W=$(mktemp -d); [ -n "$KEEP" ] || trap 'rm -rf $W' EXIT
prep() { # $1 = out prefix, stdin: header, $2: inc
	sed -n '/^#include "tx_isp_t41_vae_gen.inc"/q;p' > $1.top.h
	sed -i -e 's/^\(static u32 vae_[a-z_]*\[[^;]*\)\(;\)/\1 __attribute__((section(".vdata")))\2/' \
	       -e 's/a >= 0x80000000U \&\& a < 0xfffff000U \&\& !(a \& align)/harness_ok(a, align)/' \
	       -e 's/tg < 0x80000000U || (tg \& 3)/tg < 0x1000U || (tg \& 3)/' \
	       -e 's/return ((vae_fn_t)(uintptr_t)tg)(a0, a1, a2, a3, sp);/return harness_dispatch(tg, a0, a1, a2, a3, sp);/' \
	       -e 's/^#define vd_\(l[a-z]*\)(a, pc) .*/#define vd_\1(a, pc) vae_\1(a, pc)/' \
	       -e 's/^#define vd_\(s[a-z]\)(a, v, pc) .*/#define vd_\1(a, v, pc) vae_\1(a, v, pc)/' $1.top.h
	# #1480: the per-frame functions use the direct accessors vd_*; the random states of this fuzz harness fault
	# thousands of times per seed, so here vd_* go through the guard again (same code otherwise)
	echo '#endif' >> $1.top.h
	grep -q harness_ok $1.top.h && grep -q harness_dispatch $1.top.h && grep -q 'tg < 0x1000U' $1.top.h && grep -q 'section(".vdata")' $1.top.h || { echo "t41_vae_diff: FAIL harness patch of $1.top.h did not apply (source text changed)"; exit 1; }
	! grep -q '^#define vd_[a-z]*(a, .*\*(' $1.top.h || { echo "t41_vae_diff: vd_* still direct in $1.top.h (fuzz states would segfault)"; exit 1; }
	sed -e 's/u32 sp = (u32)(uintptr_t)vframe;/memset(vframe, 0x5a, sizeof vframe); u32 sp = (u32)(uintptr_t)vframe;/' -e 's/^static const u8 vae_rodata\(\[[0-9]*\]\) __aligned(8)/static u8 vae_rodata\1 __aligned(8) __attribute__((section(".vdata")))/' $2 > $1.gen.inc
	grep -q "memset(vframe, 0x5a" $1.gen.inc && grep -q "^static u8 vae_rodata.*section" $1.gen.inc || { echo "t41_vae_diff: FAIL gen.inc patch did not apply (source text changed)"; exit 1; }
	# openimp #539: functions rewritten into readable C (tools/t41_vae/c_functions.txt, driver/t41/tx_isp_t41_ae_c.inc)
	# dereference real pointers and cannot run on the garbage states of this harness.  Both sides get the same
	# deterministic stub for them (harness_cstub), so the comparison covers the functions still in register form;
	# the rewritten ones are proven on valid states by tools/ko_emu/oracle_t41_ae_c.py.
	python3 -I - $1.gen.inc $REPO/tools/t41_vae/c_functions.txt <<'PY'
import re, sys
inc, lst = sys.argv[1:3]
s = open(inc).read()
s = s.replace('#include "tx_isp_t41_ae_c.inc"\n', '')
names = [l.strip() for l in open(lst) if l.strip() and not l.startswith('#')]
for k, n in enumerate(names):
    s = re.sub(r'u64 noinline vae_%s\(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp\)\n\{\n.*?\n\}\n' % re.escape(n), '', s, count=1, flags=re.S)
    if not re.search(r'^u64 vae_%s\(' % re.escape(n), s, re.M): sys.exit('t41_vae_diff: %s has no prototype in the .inc' % n)
    s += 'u64 noinline vae_%s(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp) { vae_fn_enter(); return harness_cstub(%dU, a0, a1, a2, a3); }\n' % (n, k)
open(inc, 'w').write(s)
PY
}
git -C $REPO show $REF:driver/t41/tx_isp_t41_vae.h | prep $W/ref <(git -C $REPO show $REF:driver/t41/tx_isp_t41_vae_gen.inc)
prep $W/new <(cat $REPO/driver/t41/tx_isp_t41_vae_gen.inc) < $REPO/driver/t41/tx_isp_t41_vae.h
grep -o '^u64 vae_[A-Za-z0-9_]*' $W/new.gen.inc | sed 's/u64 vae_/F(/; s/$/)/' > $W/vae_fns.h
grep -o '^u64 vae_[A-Za-z0-9_]*' $W/new.gen.inc | sed 's/u64 vae_/F(/; s/$/)/' | head -17 > $W/vae_roots.h
for v in ref new; do
	gcc -O1 -g0 -falign-functions=16 -no-pie -fno-pie -w -fno-strict-aliasing -Wl,--section-start=.vdata=0x30000000 -I$W -DVAE_TOP="\"$W/$v.top.h\"" -DVAE_INC="\"$W/$v.gen.inc\"" \
		$HERE/t41_vae/vae_diff_harness.c -o $W/$v
	${TMO:+timeout $TMO }setarch -R $W/$v $N $S > $W/$v.out
done
if cmp -s $W/ref.out $W/new.out; then
	echo "t41_vae_diff: IDENTICAL ($(grep -c . $W/new.out) lines, $N seeds x $S steps, faults max $(sed -n 's/.* f=\([0-9]*\) .*/\1/p' $W/new.out | sort -n | tail -1))"
else
	echo "t41_vae_diff: DIFFER"; diff $W/ref.out $W/new.out | head -5; cp $W/ref.out $W/new.out /tmp/ 2>/dev/null; exit 1
fi
