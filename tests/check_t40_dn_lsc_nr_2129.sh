#!/bin/sh
# check_t40_dn_lsc_nr_2129.sh [--mutate] [driver/t40]   (openimp #2129)
# T40 day/night switch: the LSC mesh of the new bank keeps the sensor flip / mirror (stock tisp_lsc_dn_params_refresh 0x38350; host run of
# the real tx_isp_t40_lsc_lit.inc) and YSP / SDNS / MDNS / YDNS are packed at the live gain (stock *_dn_params_refresh; source guard).
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); d=$(cd "${1:-$H/../driver/t40}" && pwd) || exit 2
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
fn() { awk -v n="$2" 'index($0, n) == 1 && !/;$/ {p=1} p{print} p&&/^}/{exit}' "$1"; }
check() {  # $1 = recovered.c, $2 = lsc_lit.inc
	${CC:-cc} -O1 -w -DLSC_INC="\"$2\"" "$H/t40_dn_lsc_nr_2129_host.c" -o "$W/h" || { echo "check_t40_dn_lsc_nr_2129: host build failed"; return 2; }
	"$W/h" || return 1
	fn "$1" 'static int regtrace_t40_refresh_daynight_pipeline(void)' > "$W/dn"
	for p in 'tisp_ysp_main_init()):tisp_ysp_par_refresh(0, ysp_ev, 1);' 't40_sdns_init()):t40_sdns_refresh(dns_ev, 1);' \
		'regtrace_mdns_main_init_lit(width, height)):tisp_mdns_par_refresh_lit(0, dns_ev, 1);' 'tisp_ydns_main_init()):tisp_ydns_par_refresh(0, dns_ev, 1);'; do
		grep -F -A3 "${p%%:*}" "$W/dn" | grep -qF "${p#*:}" || { echo "check_t40_dn_lsc_nr_2129: no ${p#*:} after ${p%%:*}"; return 1; }
	done
	# openimp #2638: with the block switched off the switch does not program it
	awk '/^    if \(regtrace_enable_ydns\) \{$/{p=1} /^    }$/{p=0} /tisp_ydns_par_refresh\(/{n++; if (!p) e=1} END{exit e || n != 1}' "$W/dn" || { echo "check_t40_dn_lsc_nr_2129: YDNS packed outside its enable"; return 1; }
	fn "$1" 'static int regtrace_isp_block_init_once(' | grep -q 'WRITE_ONCE(regtrace_dns_ev_applied, 0xffffffffU);' || { echo "check_t40_dn_lsc_nr_2129: block init keeps the old applied gain"; return 1; }
	fn "$1" 'static void t40_sensor_flip_direct(' | tr -d ' \n' | grep -qF '((uint32_t)mode>>1)&1U,(uint32_t)mode&1U);' || { echo "check_t40_dn_lsc_nr_2129: LSC mesh does not follow the sensor flip"; return 1; }
	fn "$1" 'static void regtrace_t40_core_slake_reset(' | grep -q 'regtrace_lsc_lit_session_end();' || { echo "check_t40_dn_lsc_nr_2129: LSC orientation survives the session"; return 1; }
}
check "$d/tx_isp_t40_recovered.c" "$d/tx_isp_t40_lsc_lit.inc" || exit 1
if [ $mut = 1 ]; then
	k=0; n=0
	m() {  # $1 = c|i (file), $2 = sed script
		n=$((n + 1)); cp "$d/tx_isp_t40_recovered.c" "$W/c"; cp "$d/tx_isp_t40_lsc_lit.inc" "$W/i"
		sed "$2" "$W/$1" > "$W/x"; cmp -s "$W/x" "$W/$1" && { echo "check_t40_dn_lsc_nr_2129: mutant $n changes nothing"; return; }
		mv "$W/x" "$W/$1"; check "$W/c" "$W/i" > /dev/null 2>&1; [ $? = 1 ] && k=$((k + 1)) || echo "check_t40_dn_lsc_nr_2129: mutant $n survived: $2"
	}
	m i '/^	lsc_lit_turn_luts(b, width, height, lsc_lit_flip_en/d'
	m i 's/^	lsc_lit_turn_luts(b, width, height, lsc_lit_flip_en\[bank\], lsc_lit_mirror_en\[bank\])/	lsc_lit_turn_luts(b, width, height, lsc_lit_mirror_en[bank], lsc_lit_flip_en[bank])/'
	m i '/memset(lsc_lit_flip_en/d'
	m i '/memset(lsc_lit_mirror_en/d'
	m i 's/c1 = cols - 1; c0/c1 = cols - 2; c0/'
	m i '/if (!b->alive) {	/,/^	}/s/(uint8_t)flip/0/'
	m c '/tisp_ysp_par_refresh(0, ysp_ev, 1);/d'
	m c '/t40_sdns_refresh(dns_ev, 1);/d'
	m c '/tisp_mdns_par_refresh_lit(0, dns_ev, 1);/d'
	m c '/tisp_ydns_par_refresh(0, dns_ev, 1);/d'
	m c 's/^    if (regtrace_enable_ydns) {$/    if (regtrace_enable_ydns)/'
	m c '/regtrace_lsc_lit_session_end();/d'
	m c 's/((uint32_t)mode >> 1) & 1U, (uint32_t)mode & 1U/(uint32_t)mode \& 1U, ((uint32_t)mode >> 1) \& 1U/'
	[ $k = $n ] || exit 1
	echo "check_t40_dn_lsc_nr_2129: $k/$n mutants killed"
fi
echo "check_t40_dn_lsc_nr_2129: ok"
