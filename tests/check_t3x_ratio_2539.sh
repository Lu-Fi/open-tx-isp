#!/bin/sh
# check_t3x_ratio_2539.sh [--mutate] [driver/t32]   (openimp #2539)
# T32 / T33 SetModule_Ratio reaches the live blocks: the real glue on the host (T32 with the real SDNS / MDNS / DPC / defog
# ports), and with T33_OEM_KO and python3 unicorn the T33 row functions against the vendor module.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
n=check_t3x_ratio_2539
H=$(cd "$(dirname "$0")" && pwd); D=${1:-$H/../driver/t32}
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
fn() { awk -v n="$2" 'index($0, n) == 1 && !/;/ {p=1} p{print} p&&/^}/{exit}' "$1"; }
cut_() { awk -v a="$2" -v b="$3" 'index($0, a) == 1 {p=1} index($0, b) == 1 {if (p) exit} p{print}' "$1"; }
cat > "$W/kernel.inc" <<'EOF'
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef int8_t s8; typedef int16_t s16;
typedef int32_t s32; typedef uint64_t u64; typedef int64_t s64;
#define mutex_lock(x) ((void)0)
#define mutex_unlock(x) ((void)0)
#define WRITE_ONCE(x, v) ((x) = (v))
#define READ_ONCE(x) (x)
EOF
check() {	# $1 = the driver directory
	grep '^enum { T32_RATIO_SDNS' "$1/tx_isp_t32.h" > "$W/slots.inc"
	cut_ "$1/tx_isp_t32_tisp.c" 'static u8 pf_ratio[' '/* ---- the hooks of the ported tisp_long' > "$W/body.inc"
	cut_ "$1/tx_isp_t32_defogd.c" 'static void ratio_interp(' 'void t32_defog_show(' > "$W/defog.inc"
	cut_ "$1/tx_isp_t32_hw.c" 'static u8 t33_ratio[' 'void t33_refresh_para(u32 mode)' > "$W/body33.inc"
	fn "$1/tx_isp_t32_hw.c" 'static void t33_g16_tmo_drc(' > "$W/drc.inc"
	cut_ "$1/tx_isp_t32_tunctl.c" '#define T32_TC_RATIO(' '#ifndef TX_ISP_T33' > "$W/tc.inc"
	for s in t32 t33; do
		${CC:-cc} -O1 -w -I"$W" -I"$1" "$H/${s}_ratio_2539_host.c" -o "$W/$s" || { echo "$n: host build failed ($s)"; return 2; }
		"$W/$s" || return 1
	done
	# the glue is called: stream start, bin switch, session, both attach copies of the defog tables
	[ "$(grep -c '^	t33_ratio_replay(bin, bytes);' "$1/tx_isp_t32_hw.c")" = 2 ] &&
		[ "$(grep -c 'memcpy(defog_base, defog_sec + T32_DFG_P_TABLES' "$1/tx_isp_t32_defogd.c")" = 2 ] &&
		fn "$1/tx_isp_t32_tisp.c" 'void t32_pf_start(' | grep -q 'pf_ratio_apply(k);' &&
		fn "$1/tx_isp_t32_tisp.c" 'void t32_pf_attach_mdns(' | grep -q 'memcpy(pf.mdns.dn\[k\], sec + pf_mdns_row\[k\], 11);' &&
		[ "$(fn "$1/tx_isp_t32_tisp.c" 'int t32_pf_dn_refresh(' | grep -c '^		pf_ratio_apply(T32_RATIO_\(DPC\|MDNS\|DEFOG\));')" = 3 ] &&
		fn "$1/tx_isp_t32_tunctl.c" 'void t32_tunctl_session(' | grep -q 't32_tc_ratio_default(ch);' &&
		fn "$1/tx_isp_t32_tmo.c" 'void t32_tmo_ratio(' | grep -q 't32_tmo_api_strength_ctrl((u16 \*)(t32_tmob_rb(0) + 54)' ||
		{ echo "$n: the ratio glue is not called everywhere"; return 1; }
}
check "$D" || exit 1
if [ -n "${T32_OEM_KO:-}" ] && [ "${T33_OEM_KO:-}" = "$T32_OEM_KO" ]; then
	# the merge oracle's T32 pass hands the T32 module over in both variables; the T33 part runs in its T33 pass
	echo "$n: T33 vendor part left to the T33 pass (T33_OEM_KO is the T32 module)"
elif [ -r "${T33_OEM_KO:-}" ] && python3 -c "import unicorn, elftools" 2> /dev/null; then
	python3 "$H/t33_ratio_2539_oracle.py" "$T33_OEM_KO" "$D" || exit 1
else
	echo "$n: vendor part SKIP (T33_OEM_KO / python3 unicorn+pyelftools missing)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1
fi
if [ $mut = 1 ]; then
	k=0; t=0
	m() {	# file, sed
		t=$((t + 1)); rm -rf "$W/d"; cp -r "$D" "$W/d"; sed -i "$2" "$W/d/$1"
		cmp -s "$D/$1" "$W/d/$1" && { echo "$n: mutant $t changes nothing: $2"; return; }
		check "$W/d" > /dev/null 2>&1; [ $? = 1 ] && k=$((k + 1)) || echo "$n: mutant $t survived: $2"
	}
	m tx_isp_t32_tisp.c 's/^		pf\.sdns\.ratio = r;//'
	m tx_isp_t32_tisp.c 's/^		if (r == 128) {/		if (0) {/'
	m tx_isp_t32_tisp.c 's/pf\.mdns\.dn\[4 - k\]/pf.mdns.dn[k]/'
	m tx_isp_t32_tisp.c 's/^		memcpy(pf\.dpc\.tbl + 66, pf\.dpc\.sec + 292, 22);//'
	m tx_isp_t32_tisp.c 's/^	if (pf_w \&\& pf\.ready)$/	if (pf_w)/'
	m tx_isp_t32_tisp.c 's/^	if (pf_ratio\[T32_RATIO_MDNS\] != 128)/	if (0)/; s/^		pf_ratio_apply(T32_RATIO_MDNS);//'
	m tx_isp_t32_defogd.c 's/defog_base - T32_DFG_TUNE_TABLES/defog_c.ctx->sec + 610 - T32_DFG_TUNE_TABLES/'
	m tx_isp_t32_hw.c 's/^	t33_ratio_base(bin, bytes);//'
	m tx_isp_t32_hw.c 's/^		if (t33_ratio\[k\] != 128)$/		if (0)/'
	m tx_isp_t32_hw.c 's/^			t33_dpc_ratio_rows(t33_dpc_sec, t33_ratio_dpc, r);/			t33_dpc_ratio_rows(t33_dpc_sec, t33_dpc_sec + 32, r);/'
	m tx_isp_t32_hw.c 's/^		t33_tmo_fd_refresh = 1;		.*//'
	m tx_isp_t32_hw.c 's/^		t33_mdnsg_par_refresh(0, t33_mdns_v\[2181\], 0);.*/		t33_mdnsg_par_refresh(0, t33_mdns_v[2181], 256);/'
	m tx_isp_t32_hw.c 's/^		t33_dpf_p\.b\[3178 + k\] &= 0xf;/		t33_dpf_p.b[3178 + k] |= 0;/'
	m tx_isp_t32_hw.c 's/^	memcpy(s + 4, &ev, 4);//'
	m tx_isp_t32_tunctl.c 's/^		t32_tc\[ch\]\.ratio\[k + 4\] = 128;/		;/'
	m tx_isp_t32_tunctl.c 's/^	if (!ch)$/	if (1)/'
	m tx_isp_t32_tunctl.c 's/^	t32_tc_ratio_default(ch);//'
	[ $k = $t ] || exit 1
	echo "$n: $k/$t mutants killed"
fi
echo "$n: ok"
