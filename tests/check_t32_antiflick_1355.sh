#!/bin/sh
# check_t32_antiflick_1355.sh [--mutate] [driver/t32]   (Lu-Fi/openimp#1355)
# T32 anti-flicker on the live AE like the vendor tx-isp-t32.ko 71bfc866: tisp_s_antiflick (0xac258) ->
# tisp_ae_api_set_antiflick (0x31690), tisp_g_antiflick (0xac230) -> tisp_ae_api_get_antiflick (0x31624).
# Before, the T32 build only kept a copy (T32_TC_PAIR), the AE never left the bin's anti-flicker setting and the
# integration time was off the 50 Hz raster (IT 985 vs vendor 900).  Guard:
# 1) the T32 (non-T33) s_antiflick / g_antiflick call t32_aec_antiflick (set 0 / get 1) through t32_tc_af_live
#    (shared with T33 since #1357), no T32_TC_PAIR(antiflick;
# 2) t32_aec_antiflick runs t32_aea_set_antiflick with the deflicker hook / t32_aea_get_antiflick with
#    base = tune - (1764 - 1660) (the vendor's tparamsP + 1764 = tune + 1660);
# 3) the set made before stream-on is replayed after the AE attach (t32_tunctl_ae_attached in t32_stats_init,
#    outside pf_lock), and a new sensor session (t32_tunctl_session, #2388) clears it.
# --mutate: each listed mutation must fail the guard.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t32}
[ -f "$d/tx_isp_t32_tunctl.c" ] && [ -f "$d/tx_isp_t32_ae.c" ] && [ -f "$d/tx_isp_t32_hw.c" ] || { echo "usage: $0 [--mutate] [driver/t32]" >&2; exit 2; }
fn() { awk -v h="$2" '$0 == h {p=1} p{print} p&&/^}/{exit}' "$1"; }
run() {
	u=$1/tx_isp_t32_tunctl.c; a=$1/tx_isp_t32_ae.c; h=$1/tx_isp_t32_hw.c
	grep -q '^T32_TC_PAIR(antiflick' "$u" && { echo "check_t32_antiflick_1355: T32 antiflick is a copy only"; return 1; }
	fn "$u" 'int t32_tx_os_tisp_s_antiflick(u32 ch, void *buf)' | grep -q 't32_tc_af_live(ch, 0, buf);' \
		|| { echo "check_t32_antiflick_1355: s_antiflick does not set the live AE"; return 1; }
	fn "$u" 'int t32_tx_os_tisp_g_antiflick(u32 ch, void *buf)' | grep -q 't32_tc_af_live(ch, 1, buf)' \
		|| { echo "check_t32_antiflick_1355: g_antiflick does not read the live AE"; return 1; }
	grep -q '^static int t32_tc_af_live(u32 ch, u32 get, void \*buf) { return t32_aec_antiflick(ch, get, buf); }' "$u" \
		|| { echo "check_t32_antiflick_1355: T32 t32_tc_af_live is not t32_aec_antiflick"; return 1; }
	b=$(fn "$a" 'int t32_aec_antiflick(u32 ch, u32 get, void *buf)')
	echo "$b" | grep -q 't32_aea_set_antiflick(&c, 0, buf, aec_deflicker, NULL);' \
		|| { echo "check_t32_antiflick_1355: t32_aec_antiflick does not run t32_aea_set_antiflick"; return 1; }
	echo "$b" | grep -q 'c.base = c.tune - (T32_AEA_BASE_AF - T32_AEA_T_AFVAL);' \
		|| { echo "check_t32_antiflick_1355: get base is not tune - (1764 - 1660)"; return 1; }
	echo "$b" | grep -q 't32_aea_get_antiflick(&c, buf);' || { echo "check_t32_antiflick_1355: no t32_aea_get_antiflick"; return 1; }
	fn "$a" 'static void aec_deflicker(void *priv, u32 ch)' | grep -q 't32_ae_clac_deflicker_cfg(&aec.b, &t32_aec_iops);' \
		|| { echo "check_t32_antiflick_1355: deflicker hook is not tisp_ae_clac_deflicker_cfg"; return 1; }
	fn "$h" 'static void t32_stats_init(void)' | awk '/t32_pf_attach_ae\(/{p=1} p&&/t32_tunctl_ae_attached\(\);/{ok=1} END{exit !ok}' \
		|| { echo "check_t32_antiflick_1355: no replay after the AE attach"; return 1; }
	fn "$u" 'void t32_tunctl_ae_attached(void)' | grep -q 't32_tc_af_live(0, 0, af);' \
		|| { echo "check_t32_antiflick_1355: t32_tunctl_ae_attached does not set the live AE"; return 1; }
	fn "$u" 'void t32_tunctl_session(u32 ch)' | grep -q 'WRITE_ONCE(t32_tc_af_pend, false);' \
		|| { echo "check_t32_antiflick_1355: a new session does not clear the pending set"; return 1; }
	return 0
}
run "$d" || exit 1
echo "check_t32_antiflick_1355: ok (live set / get, deflicker hook, vendor base, replay after attach, cleared per session)"
[ $mut = 1 ] || exit 0
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
n=0
for m in 'tx_isp_t32_tunctl.c@	t32_tc_af_live(ch, 0, buf);\n	return 0;@	return 0;' \
	 'tx_isp_t32_tunctl.c@	if (!t32_tc_af_live(ch, 1, buf))\n		return 0;\n@' \
	 'tx_isp_t32_ae.c@		c.base = c.tune - (T32_AEA_BASE_AF - T32_AEA_T_AFVAL);@		c.base = c.tune;' \
	 'tx_isp_t32_hw.c@			t32_tunctl_ae_attached();@			;' \
	 'tx_isp_t32_tunctl.c@		WRITE_ONCE(t32_tc_af_pend, false);@'; do
	cp "$d"/tx_isp_t32_tunctl.c "$d"/tx_isp_t32_ae.c "$d"/tx_isp_t32_hw.c "$T/"
	f=${m%%@*}; r=${m#*@}; from=${r%%@*}; to=${r#*@}
	python3 -c 'import sys; p, a, b = sys.argv[1:4]; a = a.encode().decode("unicode_escape"); b = b.encode().decode("unicode_escape"); s = open(p).read(); assert a in s, a; open(p, "w").write(s.replace(a, b, 1))' "$T/$f" "$from" "$to" 2>/dev/null \
		|| { echo "check_t32_antiflick_1355: mutation did not apply: $from"; exit 1; }
	run "$T" >/dev/null && { echo "check_t32_antiflick_1355: mutation survived: $from"; exit 1; }
	n=$((n + 1))
done
echo "check_t32_antiflick_1355: --mutate ok ($n/5)"
