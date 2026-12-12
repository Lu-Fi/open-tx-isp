#!/bin/sh
# check_antiflick_xsoc_1357.sh [--mutate] [driver]   (Lu-Fi/openimp#1357)
# Cross-SoC follow-up of #1355: tisp_s_antiflick must reach the AE that runs, also when the streamer sets it
# before that AE exists (the vendor AE exists from tisp_init and takes every set).
# T33: vendor tisp_s_antiflick -> tisp_ae_api_set_antiflick on the live AE (our i9j path, t33_aec_api_i9j,
#      -1 before t33_aec_attach).  Before #1357 a set before stream-on was dropped and Get returned nothing.
#      Guard: T33 t32_tc_af_live is t33_aec_api_i9j (0 set / 1 get), the set is kept + replayed after
#      t33_aec_attach (t33_tisp_init_ae), Get falls back to the copy.
# T23: the lifted stock AE (t23_aelift) replayed only a non-zero mode, only on a fresh start.  A set made while
#      the lift was stopped (off too, or on a resumed stream) was lost.  Guard: such a set marks
#      t23_aelift_flicker_pend and t23_aelift_start applies the current mode (0/50/60) when it is pending.
# --mutate: each listed mutation must fail the guard.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver}
[ -f "$d/t32/tx_isp_t32_tunctl.c" ] && [ -f "$d/t32/tx_isp_t32_hw.c" ] && [ -f "$d/t23/tx_isp_t23_ae_oem_glue.inc" ] \
	|| { echo "usage: $0 [--mutate] [driver]" >&2; exit 2; }
fn() { awk -v h="$2" '$0 == h {p=1} p{print} p&&/^}/{exit}' "$1"; }
run() {
	u=$1/t32/tx_isp_t32_tunctl.c; h=$1/t32/tx_isp_t32_hw.c; g=$1/t23/tx_isp_t23_ae_oem_glue.inc
	grep -q '^static int t32_tc_af_live(u32 ch, u32 get, void \*buf) { return t33_aec_api_i9j(ch, get ? 1 : 0, buf); }' "$u" \
		|| { echo "check_antiflick_xsoc_1357: T33 set/get do not run t33_aec_api_i9j"; return 1; }
	awk '/^#ifdef TX_ISP_T33$/{t=1} t&&/^int t32_tx_os_tisp_s_antiflick\(u32 ch, void \*buf\) \{ t33_aec_api_i9j/{bad=1} END{exit bad}' "$u" \
		|| { echo "check_antiflick_xsoc_1357: T33 s_antiflick does not keep the set"; return 1; }
	fn "$u" 'int t32_tx_os_tisp_s_antiflick(u32 ch, void *buf)' | grep -q 't32_tc_af_pend = true;' \
		|| { echo "check_antiflick_xsoc_1357: s_antiflick does not mark the set pending"; return 1; }
	fn "$h" 'static noinline_for_stack void t33_tisp_init_ae(const u8 *bin, u32 bytes)' \
		| awk '/t33_aec_attach\(/{p=1} p&&/t32_tunctl_ae_attached\(\);/{ok=1} END{exit !ok}' \
		|| { echo "check_antiflick_xsoc_1357: T33 no replay after t33_aec_attach"; return 1; }
	fn "$g" 'static int t23_aelift_s_antiflick_locked(uint32_t hz)' \
		| awk '/if \(!t23_aelift_ready\) \{/{p=1} p&&/t23_aelift_flicker_pend = true;/{ok=1} END{exit !ok}' \
		|| { echo "check_antiflick_xsoc_1357: T23 a set before the lift runs is not marked pending"; return 1; }
	s=$(fn "$g" 'static void t23_aelift_start(void)')
	echo "$s" | grep -q '|| t23_aelift_flicker_pend))' \
		|| { echo "check_antiflick_xsoc_1357: T23 start does not replay a pending set"; return 1; }
	echo "$s" | grep -q 'regtrace_t23_ae_flicker_mode == 2U ? 60U : 0U);' \
		|| { echo "check_antiflick_xsoc_1357: T23 replay does not apply mode 0 (off)"; return 1; }
	return 0
}
run "$d" || exit 1
echo "check_antiflick_xsoc_1357: ok (T33 live set/get + copy + replay after attach; T23 pending set replayed incl. off)"
[ $mut = 1 ] || exit 0
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
n=0
for m in 't32/tx_isp_t32_tunctl.c@return t33_aec_api_i9j(ch, get ? 1 : 0, buf); }@return 0; }' \
	 't32/tx_isp_t32_tunctl.c@		t32_tc_af_pend = true;@		;' \
	 't32/tx_isp_t32_hw.c@		t32_tunctl_ae_attached();	/* anti-flicker set before stream-on (#1357) */@		;' \
	 't23/tx_isp_t23_ae_oem_glue.inc@		t23_aelift_flicker_pend = true;\n@' \
	 't23/tx_isp_t23_ae_oem_glue.inc@ || t23_aelift_flicker_pend))@))' \
	 't23/tx_isp_t23_ae_oem_glue.inc@regtrace_t23_ae_flicker_mode == 2U ? 60U : 0U);@60U);'; do
	mkdir -p "$T/t32" "$T/t23"
	cp "$d"/t32/tx_isp_t32_tunctl.c "$d"/t32/tx_isp_t32_hw.c "$T/t32/"; cp "$d"/t23/tx_isp_t23_ae_oem_glue.inc "$T/t23/"
	f=${m%%@*}; r=${m#*@}; from=${r%%@*}; to=${r#*@}
	python3 -c 'import sys; p, a, b = sys.argv[1:4]; a = a.encode().decode("unicode_escape"); b = b.encode().decode("unicode_escape"); s = open(p).read(); assert a in s, a; open(p, "w").write(s.replace(a, b, 1))' "$T/$f" "$from" "$to" 2>/dev/null \
		|| { echo "check_antiflick_xsoc_1357: mutation did not apply: $from"; exit 1; }
	run "$T" >/dev/null && { echo "check_antiflick_xsoc_1357: mutation survived: $from"; exit 1; }
	n=$((n + 1))
done
echo "check_antiflick_xsoc_1357: --mutate ok ($n/6)"
