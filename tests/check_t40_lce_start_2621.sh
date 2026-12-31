#!/bin/sh
# check_t40_lce_start_2621.sh [--mutate] [driver/t40]   (Lu-Fi/openimp #2621)
# T40: a session on a kept exposure (#2533) ends with the same local contrast curves whatever its first frames were.  The LCE
# moves a curve centre by one bin per changed histogram and skips the unchanged ones; without the AE ramp of stock it stopped on
# the way.  Host run of the real tx_isp_t40_lce.h on a still scene.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
h=$(cd "$(dirname "$0")" && pwd); d=${1:-$h/../driver/t40}; N=check_t40_lce_start_2621
[ -f "$d/tx_isp_t40_lce.h" ] || { echo "usage: $0 [--mutate] [driver/t40]" >&2; exit 2; }
d=$(cd "$d" && pwd)
T=$(mktemp -d) || exit 2
trap 'rm -rf "$T"' EXIT
run() { # directory with lce.h, recovered.c
	{
		echo 'static void prep(bool on) {'; grep '^    WRITE_ONCE(t40_lce_tone_left, ' "$1/r.c"; echo '}'
		grep -q t40_lce_tone_left "$1/tx_isp_t40_lce.h" && echo '#define LEFT t40_lce_tone_left' || echo '#define LEFT 0'
	} > "$1/prep.inc"
	${HOSTCC:-cc} -std=gnu11 -O1 -w -fno-strict-aliasing -I"$1" -I"$d" -o "$1/host" "$h/t40_lce_start_2621_host.c" 2> "$1/err" || { grep -m5 error "$1/err"; return 3; }
	timeout 60 "$1/host"
}
cp "$d/tx_isp_t40_lce.h" "$T/"; cp "$d/tx_isp_t40_recovered.c" "$T/r.c"
run "$T" || { echo "$N: FAIL"; exit 1; }
[ $mut = 1 ] || { echo "$N: ok"; exit 0; }
k=0
while IFS='@' read -r f m; do
	mkdir -p "$T/m"; cp "$T/tx_isp_t40_lce.h" "$T/r.c" "$T/m/"
	sed -i "$m" "$T/m/$f"; cmp -s "$T/$f" "$T/m/$f" && { echo "mutation does not apply: $m"; exit 1; }
	(run "$T/m") > "$T/out" 2>&1; rc=$?
	[ $rc = 1 ] || { echo "mutation rc $rc, not killed: $m"; exit 1; }
	k=$((k + 1))
done <<'EOF'
r.c@/WRITE_ONCE(t40_lce_tone_left, /d
r.c@s/WRITE_ONCE(t40_lce_tone_left, on ? T40_AEK_TONE : 0U);/WRITE_ONCE(t40_lce_tone_left, T40_AEK_TONE);/
r.c@s/WRITE_ONCE(t40_lce_tone_left, on ? T40_AEK_TONE : 0U);/WRITE_ONCE(t40_lce_tone_left, on ? 2U : 0U);/
tx_isp_t40_lce.h@s/? 4 : 2;/? 4 : 1;/
tx_isp_t40_lce.h@s/? 4 : 2;/? 2 : 2;/
tx_isp_t40_lce.h@s/ \&\& !(t40_lce_refresh \& 0xff))$/)/
tx_isp_t40_lce.h@s/!t40_aek.hold \&\& t40_ae_tune_st.stable == 1U) \&\& /true) \&\& /
EOF
echo "$N: $k/$k mutations killed"
