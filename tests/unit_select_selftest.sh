#!/bin/sh
# unit_select_selftest.sh: the selection of check-par (README.check-select.md) on a small tree with the real check-par recipe.
# b uses an object that a made, so it goes with a.  Every case changes one input and names the units that must run; a unit left out by mistake or a wrong record fails here.
H=$(cd "$(dirname "$0")" && pwd)
W=$(mktemp -d) || exit 2
trap 'rm -rf "${W:?}"' EXIT
fail() { echo "unit_select_selftest: FAILED: $*"; exit 1; }
unset MAKEFLAGS MAKELEVEL MFLAGS CHECK_SEL CHECK_SEL_STORE CHECK_DURATIONS CHECK_JOBS
t=$W/t/tests
mkdir -p "$t/ref" "$W/t/driver/common" "$W/t/driver/t31" "$W/t/driver/t32" "$W/t/driver/early" "$W/ext"
cp "$H/unit_select.py" "$H/check_par_one.sh" "$H/skip_detect.sh" "$H/check_par_order.sh" "$H/select_classes.txt" "$t/" || exit 2
{
	printf 'CHECK_TARGETS := a_oracle b_oracle d_oracle m_check plain_check\nCHECK_TESTS := x_test\nTEST_TIMEOUT := 60\nUFLAGS := -O1\nDFLAGS := -O1\n'
	printf 'x_test: x_test.c\n\tcc -o $@ $<\n'
	printf 'a_oracle:\n\tUF="$(UFLAGS)" sh ./orc.sh a t32\nb_oracle:\n\tsh ./orc.sh b t31\nd_oracle:\n\tUF="$(DFLAGS)" sh ./orc.sh d t32\n'
	printf 'm_check:\n\tsh ./m.sh --mutate\n\tpython3 ./m.py --mutate\nplain_check:\n\techo plain ran\n'
	sed -n '/^CHECK_JOBS ?=/,/^\.PHONY: skip_detect_selftest/p' "$H/Makefile" | sed '$d'
} > "$t/Makefile"
grep -q '^check-par:' "$t/Makefile" || fail "check-par recipe not found in tests/Makefile"
echo 'int main(void) { return 0; }' > "$t/x_test.c"
cat > "$t/orc.sh" <<'E'
set -e
. ./$1.conf
o=out; mkdir -p $o
if [ $1 = b ]; then for i in 1 2 3 4 5 6 7 8 9 10; do [ -f $o/sh.o ] || sleep 0.2; done; fi	# a makes the shared object
if [ $1 != d ]; then [ -f $o/sh.o ] || { cc -c ref/sh.c -o $o/sh.$$ && mv -f $o/sh.$$ $o/sh.o; }; x=$o/sh.o; fi
${HOSTCC:-cc} $UF -DV=$V -I../driver/early -I../driver/$2 -Iref -o $o/$1.$$ $1.c $x
$o/$1.$$ && cat ${T32_X_REF:-/dev/null} >/dev/null
for f in lst_*; do :; done
[ -z "$SKIPME" ] || echo "$1: SKIP (input missing)"
E
echo 'cat m.txt; n=$(ls ref | wc -l); f=$(mktemp); echo $n > $f; cat $f' > "$t/m.sh"
printf 'import m2, json, os\nassert m2.V and json.dumps(1) == "1"\n' > "$t/m.py"; echo 'V = 1' > "$t/m2.py"
echo m > "$t/m.txt"; : > "$t/lst_1"
for u in a b d; do echo V=1 > "$t/$u.conf"; done
printf 'int ref_a(void) { return 0; }\n' > "$t/ref/ra.h"; printf 'int sh(void) { return 0; }\n' > "$t/ref/sh.c"
printf '#include "ra.h"\n#include "a.h"\nint sh(void); int main(void) { return sh() + A - C - 1 + V - 1; }\n' > "$t/a.c"
printf '#include "b.h"\nint sh(void); int main(void) { return sh() + B - C - 1; }\n' > "$t/b.c"
printf '#include "d.h"\nint main(void) { return D - 1; }\n' > "$t/d.c"
printf '#include "../common/c.h"\n#define A 2\n' > "$W/t/driver/t32/a.h"; printf '#include "../common/c.h"\n#define B 2\n' > "$W/t/driver/t31/b.h"
echo '#define D 1' > "$W/t/driver/t32/d.h"; echo '#define C 1' > "$W/t/driver/common/c.h"
echo "# env" > "$W/ext/oenv.sh"; echo data > "$W/ext/ref.bin"; T32_X_REF=$W/ext/ref.bin; export T32_X_REF
echo x > "$W/t/driver/early/keep"
st=${CHECK_SEL_STRACE:-strace}
run() {	# $1 = mode; a fresh copy of the tree, as the full check has it (no products of an earlier run)
	cp -a "$W/t" "$W/r" || exit 2
	(cd "$W/r/tests" && make --no-print-directory check-par CHECK_JOBS=3 CHECK_SEL="$1" CHECK_SEL_STORE="$W/store" CHECK_SEL_STRACE="$st" CHECK_SEL_EXTRA="$W/ext/oenv.sh" CHECK_DURATIONS=) > "$W/log" 2>&1
	rc=$?; { echo ORACLE_ENV=1; echo V2TREE=$tree; } >> "$W/log"
	mv "$W/r" "$W/done.$((n = n + 1))"
}
n=0; tree=0123456789012345678901234567890123456789
left() { sed -n 's/^ORACLE-RES \([^ ]*\) unchanged .*/\1/p' "$W/log" | sort | tr '\n' ' ' | sed 's/_oracle//g; s/_check//g; s/ $//'; }
want() {	# $1 = case, $2 = units that may be left out: exactly these, the others ran, the log and the gate agree
	run select
	[ "$(left)" = "$2" ] || { grep '^check-select\|^CHECK-SEL' "$W/log"; fail "$1: left out '$(left)', wanted '$2'"; }
	for u in plain_check x_test; do grep -q "^ORACLE-RES $u ran$" "$W/log" || fail "$1: ordinary test $u did not run"; done
	k=$(echo $2 | wc -w)
	grep -q "^==== check summary: $((7 - 1 - k)) passed, 0 failed, 0 skipped" "$W/log" || fail "$1: summary $(grep '^==== check summary' "$W/log")"
	[ "$k" = 0 ] || grep -q "^==== check unchanged: $k unchanged.* proven by: run1 ($k)" "$W/log" || fail "$1: no 'unchanged' line for $k units"
	python3 -I "$H/unit_select.py" verify "$W/store" "$W/log" "$W/done.$n" > "$W/v" || fail "$1: gate: $(cat "$W/v")"
	c=$((c + 1))
}
refuse() {	# $1 = case: the gate must not accept the present log
	python3 -I "$H/unit_select.py" verify "$W/store" "$W/log" "$W/done.$n" > "$W/v" && fail "gate accepted: $1 ($(cat "$W/v"))"
	c=$((c + 1))
}
edit() { cp -a "$1" "$W/keep"; }
back() { cp -a "$W/keep" "$1"; }
c=0
want "no store" ""
run record; [ $rc = 0 ] || { tail -n 20 "$W/log"; fail "record run rc $rc"; }
if ! grep -q '^UNITREC-END .* units=4 ' "$W/log"; then
	if ! "$st" -o /dev/null true 2>/dev/null && grep -q '^UNITREC-END .* units=0 ' "$W/log"; then
		echo "unit_select_selftest: ok, no usable strace here: nothing is recorded, so nothing can be left out ($c cases)"; exit 0; fi
	grep '^CHECK-NOREC\|^UNITREC-END' "$W/log"; fail "record run did not record the 4 units"
fi
python3 -I "$H/unit_select.py" ingest "$W/store" "$W/log" run1 $tree >/dev/null || fail "ingest"
cp "$W/store" "$W/store.ok"
want "unchanged tree" "a b d m"
cp "$W/log" "$W/log.ok"
f=$W/t/driver/t32/a.h; edit "$f"; echo '/* */' >> "$f"; want "chip header" "d m"; back "$f"
f=$W/t/driver/t31/b.h; edit "$f"; echo '/* */' >> "$f"; want "header of another chip" "a d m"; back "$f"
f=$W/t/driver/common/c.h; edit "$f"; echo '/* */' >> "$f"; want "driver/common" "d m"; back "$f"
f=$t/a.conf; edit "$f"; echo '# x' >> "$f"; want "conf" "d m"; back "$f"
f=$t/ref/ra.h; edit "$f"; echo '/* */' >> "$f"; want "reference C" "d m"; back "$f"
f=$t/ref/sh.c; edit "$f"; echo '/* */' >> "$f"; want "shared product of a and b" "d m"; back "$f"
f=$t/Makefile; edit "$f"; sed -i 's/^UFLAGS := .*/UFLAGS := -O2/' "$f"; want "compiler flag" "d m"
back "$f"; printf 'new_check:\n\ttrue\n' >> "$f"; want "Makefile, other target" "a b d m"
back "$f"; sed -i '1i export ZZ = 1' "$f"; want "Makefile, exported variable" ""; back "$f"
f=$t/orc.sh; edit "$f"; echo '#' >> "$f"; want "oracle script" "m"; back "$f"
f=$t/check_par_one.sh; edit "$f"; echo '#' >> "$f"; want "check harness" ""; back "$f"
f=$W/ext/ref.bin; edit "$f"; echo x >> "$f"; want "reference data outside the tree" "m"; back "$f"
cp "$W/t/driver/t32/d.h" "$W/t/driver/early/d.h"; want "header that now shadows another" "a b m"; mv "$W/t/driver/early/d.h" "$W/"
: > "$t/lst_2"; want "new file under a glob" "m"; mv "$t/lst_2" "$W/"
f=$t/m2.py; edit "$f"; echo '#' >> "$f"; want "imported python module" "a b d"; back "$f"
: > "$t/new.py"; want "new python file nobody imports" "m"; mv "$t/new.py" "$W/"
echo 'dumps = lambda x: "1"' > "$t/json.py"; want "python file that shadows a module" ""; mv "$t/json.py" "$W/ext/"
f=$W/ext/oenv.sh; edit "$f"; echo "#" >> "$f"; want "script that sets the oracle environment" ""; back "$f"
mv "$W/ext/oenv.sh" "$W/ext/oenv.off"; want "that script missing" ""; run record; grep -q "^UNITREC-END .* units=[1-9]" "$W/log" && fail "recorded without that script"
mv "$W/ext/oenv.off" "$W/ext/oenv.sh"
want "tree restored" "a b d m"
HOSTCC=$W/ext/cc; printf '#!/bin/sh\nexec cc "$@"\n' > "$HOSTCC"; chmod +x "$HOSTCC"; export HOSTCC; want "other compiler" ""; unset HOSTCC
T32_NEW=1; export T32_NEW; want "environment" ""; unset T32_NEW
# damaged, missing and old records
head -c 300 "$W/store.ok" > "$W/store"; want "damaged store" ""
mv "$W/store" "$W/store.bad"; want "store missing" ""
cat > "$W/tamper.py" <<'E'
import gzip, json, sys
d = json.load(gzip.open(sys.argv[1], 'rt')); r = d['units']['a_oracle'][0]
if sys.argv[3] == 'run': r['run'] = 'other'
elif sys.argv[3] == 'input': r['in'].pop()
elif sys.argv[3] == 'gone': d['units'].pop('a_oracle')
with gzip.open(sys.argv[2], 'wt') as f: json.dump(d, f)
E
for k in run input gone; do python3 -I "$W/tamper.py" "$W/store.ok" "$W/store" $k; want "record damaged ($k)" "b d m"; done
cp "$W/log.ok" "$W/log"; n=2; refuse "a unit left out without its record"
cp "$W/store.ok" "$W/store"
sed 's/^ORACLE-RES a_oracle unchanged .*/ORACLE-RES a_oracle unchanged 00000000000000000000/' "$W/log.ok" > "$W/log"; refuse "unknown record id"
grep -v '^ORACLE-RES a_oracle' "$W/log.ok" > "$W/log"; refuse "count and names differ"
cp "$W/log.ok" "$W/log"; echo '/* */' >> "$W/done.$n/driver/t32/a.h"; refuse "tree is not the recorded one"
# no record from red, skipped or foreign runs
printf '#define A 3\n#define C 1\n' > "$W/t/driver/t32/a.h"; SKIPME=1; export SKIPME; run record; unset SKIPME
grep -q '^UNITREC-END .* units=1 ' "$W/log" || fail "a red or skipped unit was recorded"
sed 's/^V2TREE=.*//' "$W/log.ok" > "$W/log"; python3 -I "$H/unit_select.py" ingest "$W/store" "$W/log" run2 $tree >/dev/null && fail "ingest took a log without a tree"
echo "unit_select_selftest: ok, $c selection and gate cases"
