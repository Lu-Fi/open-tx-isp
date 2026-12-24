#!/bin/sh
# check_proof_audit_soc_1885.sh [--mutate]   (openimp #1885)
# tests/t33_binoracle/proof_audit.py calls a one-line body a stub only when the vendor function is not trivial too.
# That size must come from the vendor module of the conf's own SoC (T32_OEM_KO for t32-* confs, T33_OEM_KO for the
# rest) in the block run (run.sh) and in the global run alike; it used to come from T33_OEM_KO in both, so a t32-*
# block was rated against the T32 module in its block run and against the T33 module in t33_proof_audit, and no
# STUBS setting passed both.  Runs the real proof_audit.py / run.sh on a small copy of the tree with two fake
# vendor objects (host cc): function g_one is big in one and trivial in the other.
H=$(cd "$(dirname "$0")" && pwd); ME=check_proof_audit_soc_1885
CC=${HOSTCC:-cc}
if ! python3 -c "import elftools" 2>/dev/null || ! command -v "$CC" >/dev/null 2>&1; then
	echo "$ME: SKIP (python3 pyelftools / host cc missing)"; [ "${T40_ORACLE_STRICT:-0}" = 1 ] && exit 1; exit 0
fi
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
B=$T/tests/t33_binoracle
mkdir -p "$B" "$T/driver/t32" "$T/ko"
cat > "$T/driver/t32/g1885.h" <<'EOF'
static inline int t33_g_one(int a)
{
	return a;
}
EOF
cat > "$B/g1885.c" <<'EOF'
#include "g1885.h"
int bo_g_one(int a)
{
	return t33_g_one(a);
}
EOF
conf() {	# $1 = block name, $2 = STUBS
	{
		echo "SRC=g1885.c"; echo "PROVES=''"; echo "STUBS='$2'"
		echo "FUNCS='"; echo "g_one bo_g_one v0 u32"; echo "'"
		echo "MUTATIONS='g1885.h|return a;|return a + 1;'"
	} > "$B/$1.conf"
}
echo 'int g_one(int a) { return a; }' > "$T/ko/tiny.c"
{
	echo 'int g_one(int a) { volatile int v = a;'
	i=0; while [ $i -lt 40 ]; do echo ' v += 3; v ^= 5;'; i=$((i + 1)); done
	echo ' return v; }'
} > "$T/ko/big.c"
"$CC" -O0 -c "$T/ko/tiny.c" -o "$T/ko/tiny.o" && "$CC" -O0 -c "$T/ko/big.c" -o "$T/ko/big.o" ||
	{ echo "$ME: FAIL (host cc cannot build the fake vendor objects)"; exit 1; }
TINY=$T/ko/tiny.o; BIG=$T/ko/big.o

# audit <T32 module or -> <T33 module or -> <strict> [proof_audit args]: prints the output, returns its exit code
audit() {
	a=$1; b=$2; s=$3; shift 3
	( unset T32_OEM_KO T33_OEM_KO T40_ORACLE_STRICT
	  [ "$a" = - ] || export T32_OEM_KO="$a"; [ "$b" = - ] || export T33_OEM_KO="$b"; [ "$s" = 0 ] || export T40_ORACLE_STRICT=1
	  python3 "$B/proof_audit.py" --check "$@" 2>&1 )
}
# block <T33_OEM_KO of the block run> <block>: the audit step of run.sh (no cross compiler: it ends in SKIP after the audit)
block() {
	( unset T32_OEM_KO T33_OEM_KO T40_ORACLE_STRICT T33_CC T40_CC; export T33_OEM_KO="$1"; sh "$B/run.sh" "$2" 2>&1 )
}
want() {	# $1 = case, $2 = expected exit code (0 / 1), $3 = text the output must hold (or ''), then the command
	wn=$1; we=$2; wt=$3; shift 3
	wo=$("$@"); wrc=$?; [ $wrc -eq 0 ] || wrc=1
	if [ $wrc -ne "$we" ] || { [ -n "$wt" ] && ! printf '%s\n' "$wo" | grep -q "$wt"; }; then
		[ -n "$QUIET" ] || { echo "$ME: FAIL case $wn: rc $wrc (want $we${wt:+, text \"$wt\"})"; printf '%s\n' "$wo" | tail -4; }
		return 1
	fi
}
cases() {
	bad=0
	# A: T32 module big, T33 module trivial; the t32-* conf lists the stub, the T33 conf has an ok one-liner
	conf t32-g1885 g_one; conf g1885 ''
	want A-global 0 '' audit "$BIG" "$TINY" 0 || bad=$((bad + 1))
	want A-block 0 'SKIP (T33_OEM_KO' block "$BIG" t32-g1885 || bad=$((bad + 1))
	# B: the same stub not listed: both runs must fail with the T32 size
	conf t32-g1885 ''
	want B-global 1 'block t32-g1885 function g_one is stub' audit "$BIG" "$TINY" 0 || bad=$((bad + 1))
	want B-block 1 'block t32-g1885 function g_one is stub' block "$BIG" t32-g1885 || bad=$((bad + 1))
	# C: modules swapped: the t32-* one-liner is ok, the T33 conf is rated against the T33 module
	want C-global 1 'block g1885 function g_one is stub' audit "$TINY" "$BIG" 0 || bad=$((bad + 1))
	want C-t32 0 '' audit "$TINY" "$BIG" 0 --block t32-g1885 || bad=$((bad + 1))
	# D: no T32 module: never rated against the T33 one; a listed name stays listed, visible SKIP, strict fails
	conf t32-g1885 g_one
	want D-none 0 'SKIP (vendor size of 1 trivial body unchecked: T32_OEM_KO' audit - "$BIG" 0 --block t32-g1885 || bad=$((bad + 1))
	want D-strict 1 'T40_ORACLE_STRICT' audit - "$BIG" 1 --block t32-g1885 || bad=$((bad + 1))
	return $bad
}
cp "$H/t33_binoracle/proof_audit.py" "$H/t33_binoracle/run.sh" "$B/"
cases || { echo "$ME: FAIL"; exit 1; }
if [ "$1" = "--mutate" ]; then
	k=0; n=0
	mut() {	# $1 = file, $2 = sed expression: the mutated copy must fail at least one case
		n=$((n + 1))
		cp "$H/t33_binoracle/proof_audit.py" "$H/t33_binoracle/run.sh" "$B/"
		sed -i "$2" "$B/$1"
		if cmp -s "$B/$1" "$H/t33_binoracle/$1"; then echo "$ME: mutation $n did not apply: $2"; return; fi
		if QUIET=1 cases; then echo "$ME: mutant $n survived: $2"; else k=$((k + 1)); fi
	}
	mut proof_audit.py "s/return 'T32_OEM_KO' if blk.startswith('t32-') else 'T33_OEM_KO'/return 'T33_OEM_KO'/"
	mut proof_audit.py "s/return 'T32_OEM_KO' if blk.startswith('t32-') else 'T33_OEM_KO'/return 'T32_OEM_KO'/"
	mut run.sh '/^case "\$B" in t32-\*) T32_OEM_KO=/d'
	mut proof_audit.py "s/('unverified' if fn in c\['stubs'\] else 'ok')/'ok'/"
	mut proof_audit.py "s/if a.check and strict:/if False:/"
	mut proof_audit.py "s/^        for var in sorted(unchecked):/        for var in []:/"
	[ $k -eq $n ] || { echo "$ME: FAIL ($k/$n mutants killed)"; exit 1; }
	echo "$ME: $k/$n mutants killed"
fi
echo "$ME: ok"
