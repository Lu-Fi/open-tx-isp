#!/bin/sh
# check_t40_antiflick_session_2625.sh [--mutate] [driver/t40]   (Lu-Fi/openimp #2625)
# T40: a SetAntiFlickerAttr made before the block init of a session reaches the AE context in every session, not only in the
# first one after the module load.  Host run of the real ioctl head, block-init step, pset replay and pending helpers.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
h=$(cd "$(dirname "$0")" && pwd); d=${1:-$h/../driver/t40}; s=$d/tx_isp_t40_recovered.c; N=check_t40_antiflick_session_2625
[ -f "$s" ] || { echo "usage: $0 [--mutate] [driver/t40]" >&2; exit 2; }
T=$(mktemp -d) || exit 2
trap 'rm -rf "$T"' EXIT
fn() { awk -v h="$2" '!p&&index($0,h)==1{b="";p=1} p==1{b=b $0 "\n"; if(/;$/){p=0} else if(/^\{/){p=2; printf "%s",b; next}} p==2{print} p==2&&/^}/{exit}' "$1"; }
run() { # source
	{
		fn "$1" 'static bool t40_pset_wanted('
		fn "$1" 'static bool t40_antiflick_window('
		fn "$1" 'static void t40_antiflick_pending_apply('
		fn "$1" 'static void t40_pset_replay('
		# the ioctl up to the point where a set or get goes to the control handlers
		fn "$1" 'static long regtrace_isp_m0_default_tuning_ioctl(' | awk '/^    wire\[0\] = /{print "    return handler(&ctrl);\n}"; exit} {print}'
	} > "$T/ioctl.inc"
	awk '/T40-ANTIFLICK-DEFER/{p=1} p&&/if \(t40_runmode_pending_valid\)/{exit} p{print}' "$1" > "$T/init.inc"
	grep -q 'return handler' "$T/ioctl.inc" && [ -s "$T/init.inc" ] || { echo "source pieces not found"; return 3; }
	${HOSTCC:-cc} -std=gnu11 -O1 -w -fno-strict-aliasing -I"$T" -o "$T/host" "$h/t40_antiflick_session_2625_host.c" 2> "$T/err" || { head -5 "$T/err"; return 3; }
	timeout 20 "$T/host"
}
run "$s" || { echo "$N: FAIL"; exit 1; }
[ $mut = 1 ] || { echo "$N: ok"; exit 0; }
k=0
while read -r m; do
	sed "$m" "$s" > "$T/m.c"
	cmp -s "$s" "$T/m.c" && { echo "mutation does not apply: $m"; exit 1; }
	(run "$T/m.c") > "$T/out" 2>&1; rc=$?
	[ $rc = 1 ] || [ $rc = 124 ] || { echo "mutation rc $rc, not killed: $m"; exit 1; }
	k=$((k + 1))
done <<'EOF'
s/^    hit = !READ_ONCE(t40_pset_live) || no_tuning;/    hit = no_tuning;/
s/^    hit = !READ_ONCE(t40_pset_live) || no_tuning;/    hit = !READ_ONCE(t40_pset_live);/
s/^    hit = !READ_ONCE(t40_pset_live) || no_tuning;/    hit = true;/
s/^        t40_antiflick_pending_a2 = READ_ONCE(regtrace_running_mode) ? 1U : 0U;/        t40_antiflick_pending_a2 = 0;/
s/^        hit = hit && t40_antiflick_pending_valid;/        ;/
s/^        af\[1\] = af\[0\] ? t40_antiflick_pending\[1\] & 0xffU : 0;/        af[1] = t40_antiflick_pending[1];/
s/^    if (c->id != 0x08000026U || c->vinum || c->dir > 1U)/    if (c->id != 0x08000026U || c->dir > 1U)/
s/^    if (c->id != 0x08000026U || c->vinum || c->dir > 1U)/    if (c->vinum || c->dir > 1U)/
s/^    if (!n \&\& !af)/    if (!n)/
s/^    if (n || af)/    if (n)/
s/ \&\& af_try++ < 4U;/;/
s/^    af = t40_antiflick_pending_valid \&\& !READ_ONCE(t40_pset_live) /    af = t40_antiflick_pending_valid /
/^static void t40_antiflick_pending_apply(void)$/,/^}/s/^    t40_antiflick_pending_valid = false;/    ;/
/T40-ANTIFLICK-DEFER/,/else if/s/^        t40_antiflick_pending_apply();/        ;/
EOF
echo "$N: $k/$k mutations killed"
