#!/bin/sh
# T32/T33 VIC hold release value (openimp #2177): the driver's t33_vic_hold_tick, t33_hw_flip_stop and the
# bin switch hold event (T33 t33_binsw_event, T32 t32_binsw_event) run in the host model for both builds;
# release 0x4410 for sensor data type 2 else 0x4440 (vendor tx-isp-t33.ko 0x2fc8-0x2ff4, T32 #689).
# The flip work must set the value too.  Every mutant must fail.  Usage: check_t33_vic_rel_2177.sh [driver dir]
D=${1:-$(dirname "$0")/../driver}
CC=${CC:-cc}
HOST=$(dirname "$0")/t33_vic_rel_2177_host.c
T=$(mktemp -d /tmp/t33vicrel.XXXXXX) || exit 1
trap 'rm -rf "$T"' EXIT
body() { awk -v s="$2" 'index($0, s) == 1 && !/;$/ {on = 1} on {print} on && /^}/ {exit}' "$1"; }
run() { # <hw.c> <build: t32|t33> <tag>
	def= ev=t32_binsw_event
	[ "$2" = t33 ] && def=-DTX_ISP_T33 ev=t33_binsw_event
	{ body "$1" 'static void t33_vic_hold_tick('; body "$1" 'void t33_hw_flip_stop('; body "$1" "static int $ev("; } >"$T/$3.bodies"
	[ "$(grep -c '^}' "$T/$3.bodies")" = 3 ] || { echo "t33_vic_rel: $3: bodies not found"; return 2; }
	awk -v bf="$T/$3.bodies" '$0 == "REL_BODIES" {while ((getline l < bf) > 0) print l; next} {print}' "$HOST" >"$T/$3.c"
	$CC -O1 -w $def -DBINSW_EVENT=$ev "$T/$3.c" -o "$T/$3" || return 2
	"$T/$3" >"$T/$3.log" 2>&1 || return 1
}
fw() { body "$1" 'static void t33_flip_work(' | grep -q 't32_flip_vic_rel = t32_core_sensor_data_type() == 2 ? 0x4410 : 0x4440;'; }
hw=$D/t32/tx_isp_t32_hw.c
[ -f "$hw" ] || { echo "usage: $0 [driver dir]" >&2; exit 2; }
rc=0
for b in t32 t33; do
	run "$hw" $b ok-$b || { echo "t33_vic_rel_2177: $b FAIL"; tail -3 "$T/ok-$b.log"; rc=1; }
done
fw "$hw" || { echo "t33_vic_rel_2177: flip work does not pick the release value"; rc=1; }
[ $rc = 0 ] || exit 1
n=0
mut() { # <name> <build|fw> <sed>
	n=$((n + 1))
	sed "$3" "$hw" >"$T/m$n.c"
	cmp -s "$hw" "$T/m$n.c" && { echo "t33_vic_rel_2177: mutant $1 did not apply"; exit 1; }
	if [ "$2" = fw ]; then
		fw "$T/m$n.c" && { echo "t33_vic_rel_2177: mutant $1 survived"; exit 1; }
	else
		run "$T/m$n.c" "$2" m$n
		r=$?
		[ $r = 2 ] && { echo "t33_vic_rel_2177: mutant $1 does not build"; exit 1; }
		[ $r = 0 ] && { echo "t33_vic_rel_2177: mutant $1 survived"; exit 1; }
	fi
	echo "t33_vic_rel_2177: mutant $1 killed"
}
mut t33-binsw-no-pick t33 '/vic_core_ops_ioctl 0x1000007: max(ev\[0\], 1) frames/{n;/#2177/d}'
mut t32-binsw-no-pick t32 '/^static int t32_binsw_event(/,/^}/{/t32_flip_vic_rel = /d}'
mut swap-values t33 '/^static int t33_binsw_event(/,/^}/s/? 0x4410 : 0x4440/? 0x4440 : 0x4410/'
mut type1 t33 '/^static int t33_binsw_event(/,/^}/s/== 2 ? 0x4410/== 1 ? 0x4410/'
mut tick-const t33 '/^static void t33_vic_hold_tick(/,/^}/s/0x1a8, t32_flip_vic_rel)/0x1a8, 0x4440)/'
mut stop-const t33 '/^void t33_hw_flip_stop(/,/^}/s/0x1a8, t32_flip_vic_rel)/0x1a8, 0x4440)/'
mut tick-vic1 t32 '/^static void t33_vic_hold_tick(/,/^}/s/t32_vic_wr(1, 0x1a8/t32_vic_wr(0, 0x1a8/'
mut tick-early t33 's/if (t33_vic_hold \&\& --t33_vic_hold <= 0) {/if (t33_vic_hold \&\& --t33_vic_hold <= 1) {/'
mut ev-max t33 '/^static int t33_binsw_event(/,/^}/s/(int)ev\[0\] > 0 ? (int)ev\[0\] : 1/(int)ev[0]/'
mut flipwork-no-pick fw '/^static void t33_flip_work(/,/^}/{/t32_flip_vic_rel = /d}'
echo "t33_vic_rel_2177: PASS ($n mutants killed)"
