#!/bin/sh
# check_t23_749_session_clear.sh [--mutate] [driver/t23]   (Lu-Fi/openimp#749, user decision 2026-12-12)
# The manual AE words are cleared only at the first stream start of a NEW tx-isp session (flag set by the
# first open after the last close, t23_aelift_session_open), not at a stream restart inside the session.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t23}
[ -f "$d/tx_isp_t23_ae_oem_glue.inc" ] || { echo "usage: $0 [--mutate] [driver/t23]" >&2; exit 2; }
F=check_t23_749_session_clear
run() {
	g=$1/tx_isp_t23_ae_oem_glue.inc; c=$1/tx_isp_t23_core.c; fail=0
	fn=$(awk '/^static void t23_aelift_start\(void\)/{on=1} on{print} on&&/^}/{exit}' "$g")
	echo "$fn" | grep -q 'fresh = t23_aelift_new_session;' || { echo "$F: fresh not taken from the session flag"; fail=1; }
	echo "$fn" | grep -q 'if (!ret && fresh) {' || { echo "$F: manual clear not gated by fresh"; fail=1; }
	echo "$fn" | awk '/fresh = t23_aelift_new_session;/{a=NR} /t23_aelift_new_session = false;/{b=NR} END{exit !(a&&b&&a<b)}' \
		|| { echo "$F: fresh not read before the flag is cleared"; fail=1; }
	echo "$fn" | grep -q 'man\[\] = { 0, 15, 16, 17, 38, 26, 18, 19, 28, 39 }' || { echo "$F: manual word list changed"; fail=1; }
	echo "$fn" | grep -q 'c\[man\[k\]\] = 0;' || { echo "$F: manual words not cleared"; fail=1; }
	blk=$(awk '/^static int regtrace_tx_isp_open\(/{on=1} on{print} on&&/^}/{exit}' "$c")
	echo "$blk" | awk '/atomic_inc_return\(&regtrace_tx_isp_open_count\) == 1/{a=1} a&&/t23_aelift_session_open\(\);/{ok=1} END{exit !ok}' \
		|| { echo "$F: only the first open marks a new session"; fail=1; }
	return $fail
}
if [ $mut -eq 0 ]; then
	run "$d" && echo "$F: OK"; exit $?
fi
run "$d" || { echo "$F: base already fails"; exit 1; }
t=$(mktemp -d) || exit 2; trap 'rm -rf "$t"' EXIT; bad=0
m() { # name sed-expr file
	rm -rf "$t/d"; mkdir "$t/d"; cp "$d"/tx_isp_t23_ae_oem_glue.inc "$d"/tx_isp_t23_core.c "$t/d/"
	sed -i "$2" "$t/d/$3"
	if run "$t/d" >/dev/null 2>&1; then echo "$F: mutation '$1' NOT caught"; bad=1; else echo "$F: mutation '$1' caught"; fi
}
m ungated 's/if (!ret \&\& fresh) {/if (!ret) {/' tx_isp_t23_ae_oem_glue.inc
m always-fresh 's/fresh = t23_aelift_new_session;/fresh = true;/' tx_isp_t23_ae_oem_glue.inc
m read-late 's/fresh = t23_aelift_new_session;.*/fresh = false;/' tx_isp_t23_ae_oem_glue.inc
m no-clear 's/c\[man\[k\]\] = 0;/c[man[k]] = c[man[k]];/' tx_isp_t23_ae_oem_glue.inc
m word-list 's/{ 0, 15, 16, 17, 38, 26/{ 15, 16, 17, 38, 26/' tx_isp_t23_ae_oem_glue.inc
m open-every 's/atomic_inc_return(&regtrace_tx_isp_open_count) == 1/atomic_inc_return(\&regtrace_tx_isp_open_count) >= 1/' tx_isp_t23_core.c
m open-no-mark 's/t23_aelift_session_open();/(void)0;/' tx_isp_t23_core.c
[ $bad -eq 0 ] && echo "$F: mutations OK"; exit $bad
