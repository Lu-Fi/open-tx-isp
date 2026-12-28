#!/bin/sh
# check_t41_g_ctrl_1410.sh [--mutate] [driver/t41]   (openimp #1410)
#
# The lifted T41 tx_isp_core_ops_g_ctrl called 20+ getters through 1-argument
# casts (no reply buffer) and copied uninitialised stack to user space.  It had
# no caller: /dev/isp-m0 tuning runs the typed handlers of
# isp_core_tunning_unlocked_ioctl and refuses everything else with -ENOTTY, so
# g_ctrl, its only caller isp_core_tunning_default_ioctl_isra_80 and the
# compiled-out tail after that -ENOTTY were removed.  This guard keeps them out:
#  - no definition of / call to tx_isp_core_ops_g_ctrl or
#    isp_core_tunning_default_ioctl(_isra_80) in driver/t41/*.c,
#  - isp_core_tunning_unlocked_ioctl_body ends right after its -ENOTTY gate,
#  - no function outside the known-dead list calls a 2+ argument getter
#    (tisp_g_* / tisp_get_* / tisp_ae_*get* / tisp_awb_*get*) through a
#    1-argument cast,
#  - with T41_RECOVERED_O (built tx_isp_t41_recovered.o) and NM: neither
#    symbol is defined or referenced in the object.
# --mutate: a revived g_ctrl, code after the gate or a new 1-arg getter call must fail, each with its own message
# (before openimp #2162 all three died on a comment: grep names no file when the mutant directory holds one .c file).
# Exit 0 = ok, 1 = violation.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t41}
f=$d/tx_isp_t41_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t41]" >&2; exit 2; }
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
# dead lifted helpers that held 1-arg getter casts: removed (openimp #1414, tests/check_t41_dead_lift.sh)
DEAD=''
run() {  # $1 = driver dir
	r=$1/tx_isp_t41_recovered.c
	if grep -HnE '\b(tx_isp_core_ops_g_ctrl|isp_core_tunning_default_ioctl(_isra_80)?)[[:space:]]*\(' "$1"/*.c |
		grep -vE '^[^:]+:[0-9]+:[[:space:]]*(/?\*|//)' | grep -q .; then
		echo "check_t41_g_ctrl_1410: lifted tx_isp_core_ops_g_ctrl / isp_core_tunning_default_ioctl is back"; return 1
	fi
	awk '/^static int64_t isp_core_tunning_unlocked_ioctl_body\(uintptr_t filp_addr, uint32_t cmd_code, uint32_t arg_addr\)$/ {p=1}
		p && /^    return -ENOTTY;$/ {g=1; next}
		g && /^#line [0-9]+$/ {next}
		g {ok = ($0 == "}"); exit}
		END {exit !(g && ok)}' "$r" ||
		{ echo "check_t41_g_ctrl_1410: code after the isp-m0 -ENOTTY gate"; return 1; }
	awk -v dead="$DEAD" '
		BEGIN {n = split(dead, a); for (i = 1; i <= n; i++) D[a[i]] = 1}
		/^[a-zA-Z_][a-zA-Z0-9_ *]*[ *]([a-zA-Z_][a-zA-Z0-9_]*)\(.*\)[ ]*;$/ {   # prototype: count parameters
			s = $0; sub(/\).*/, "", s); nm = s; sub(/\(.*/, "", nm); sub(/.*[ *]/, "", nm); sub(/^[^(]*\(/, "", s)
			P[nm] = (s == "void" || s == "") ? 0 : split(s, x, ",")
		}
		/^[a-zA-Z_].*\)[ ]*\{?$/ && !/;[ ]*$/ {fn = $0; sub(/\(.*/, "", fn); sub(/.*[ *]/, "", fn)}
		match($0, /\(\(uintptr_t \(\*\)\(uintptr_t\)\)\(uintptr_t\)(tisp_g_[A-Za-z0-9_]+|tisp_get_[A-Za-z0-9_]+|tisp_a(e|wb)_[A-Za-z0-9_]*get[A-Za-z0-9_]*)\)\(/) {
			c = substr($0, RSTART, RLENGTH); sub(/^.*\(uintptr_t\)/, "", c); sub(/\)\($/, "", c)
			L[++k] = c; F[k] = fn; N[k] = NR
		}
		END {for (i = 1; i <= k; i++) if ((L[i] in P) && P[L[i]] >= 2 && !(F[i] in D)) {
			printf "check_t41_g_ctrl_1410: %s calls %s (%d args) with one argument, line %d\n", F[i], L[i], P[L[i]], N[i]; bad = 1}
			exit bad}' "$r" || return 1
	if [ -n "${T41_RECOVERED_O:-}" ] && [ -f "$T41_RECOVERED_O" ]; then
		${NM:-nm} "$T41_RECOVERED_O" 2>/dev/null | grep -qE ' (tx_isp_core_ops_g_ctrl|isp_core_tunning_default_ioctl_isra_80)$' &&
			{ echo "check_t41_g_ctrl_1410: symbol in $T41_RECOVERED_O"; return 1; }
	fi
	return 0
}
run "$d" || exit 1
if [ $mut = 1 ]; then
	m=0
	mutant() {  # $1 = name, $2 = text of the expected message, stdin = sed script applied to tx_isp_t41_recovered.c
		rm -rf "$W/d"; mkdir "$W/d"; sed -f /dev/stdin "$f" > "$W/d/tx_isp_t41_recovered.c"
		cmp -s "$f" "$W/d/tx_isp_t41_recovered.c" && { echo "check_t41_g_ctrl_1410: mutant '$1' did not apply"; m=1; return; }
		if run "$W/d" > "$W/msg"; then echo "check_t41_g_ctrl_1410: mutant '$1' survived"; m=1
		elif ! grep -qF -- "$2" "$W/msg"; then echo "check_t41_g_ctrl_1410: mutant '$1' died for another reason: $(head -1 "$W/msg")"; m=1; fi
	}
	mutant revive 'lifted tx_isp_core_ops_g_ctrl' <<'EOF'
/^static int64_t isp_core_tunning_unlocked_ioctl_body(uintptr_t a0, uint32_t a1, uint32_t a2);$/a\
int64_t tx_isp_core_ops_g_ctrl(uint32_t a0, uintptr_t a1, uintptr_t a2, uint32_t a3) { return -1; }
EOF
	mutant tail 'code after the isp-m0' <<'EOF'
/^    return -ENOTTY;$/a\
    cmd_code = 0;
EOF
	mutant onearg 'calls tisp_ae_get_fps (2 args) with one argument' <<'EOF'
0,/^    return -ENOTTY;$/s/^    return -ENOTTY;$/    ((uintptr_t (*)(uintptr_t))(uintptr_t)tisp_ae_get_fps)(cmd_code);\n    return -ENOTTY;/
EOF
	[ $m = 0 ] || exit 1
	echo "check_t41_g_ctrl_1410: ok (3/3 mutants killed)"
	exit 0
fi
echo "check_t41_g_ctrl_1410: ok"
