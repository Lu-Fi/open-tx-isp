#!/bin/sh
# check_t32_af_session_2388.sh [--mutate] [driver]   (Lu-Fi/openimp#2388)
# T32 / T33: a new sensor session starts with the anti-flicker of the IQ bin, a set of the session survives the
# stream-off / on, and the get answers the same state at every step.  Vendor: the AE tune pointer is the bin copy
# tparamsP[ch] + 104 (tx-isp-t32.ko 71bfc866 tisp_ae_init 0x2e4f8, T33 3028d4ac 0x33cd0 + 112) that lib_tisp_init
# loads at S_INPUT on (ispcore_core_ops_init 0xb4cf4); isp_core_tunning_open (0x5eb8) does not touch the AE.
# Before, the sets were cleared at the isp-m0 open, after the stream-on had already replayed the last session's.
# 1) host model t32_af_session_2388_host.c on the functions cut out of the driver (T32 and T33 build): S_INPUT,
#    stream-on, tuning open, sets in the vendor order against one tune block per session;
# 2) S_INPUT on calls t32_tunctl_session only for an input that was off, before the stream-on; the session clears
#    the block sets of its channel (t32_tunblk_open) and the face AE too;
#    The plain copies of the BCSH / CSCCR / MSCA sets are cleared as well: lib_tisp_init allocates their contexts anew
#    and lib_tisp_deinit frees them (openimp #2442);
# 3) the /proc line of T32 and T33 uses the tuning get, the AE counters line follows the live words.
# --mutate: each listed mutation must fail the guard.
F=check_t32_af_session_2388
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
here=$(cd "$(dirname "$0")" && pwd)
d=${1:-$here/../driver}
[ -f "$d/t32/tx_isp_t32_tunctl.c" ] || { echo "usage: $0 [--mutate] [driver]" >&2; exit 2; }
CC=${CC:-cc}
T=$(mktemp -d) || exit 2; trap 'rm -rf "$T"' EXIT
fn() { awk -v h="$2" '$0 == h {p=1} p{print} p&&/^}/{exit}' "$1"; }
model() { # <driver> <define>
	u=$1/t32/tx_isp_t32_tunctl.c; b=$1/t32/tx_isp_t32_tunblk.c; s=$1/t32/tx_isp_t32_stats.h
	rm -rf "$T/m"; mkdir -p "$T/m"
	sess='((void)(ch))'
	{
		echo 'static bool t32_tc_af_pend, t32_tc_face_pend;'
		fn "$s" 'static inline void t32_aea_get_antiflick(const struct t32_aea_ctx *c, u8 *out)'
		awk '/^static inline void t32_aea_set_antiflick\(/{p=1} p{print} p&&/^}/{exit}' "$s"
		fn "$b" 'int t32_tunblk_bin_antiflick(void *buf)'
		fn "$u" 'int t32_tx_os_tisp_s_antiflick(u32 ch, void *buf)'
		fn "$u" 'int t32_tx_os_tisp_g_antiflick(u32 ch, void *buf)'
		fn "$u" 'void t32_tunctl_ae_attached(void)'
		fn "$u" 'void t32_tunctl_open(void)'
		fn "$u" 'void t32_tunctl_session(u32 ch)'
	} > "$T/m/cut.inc"
	grep -q '^void t32_tunctl_session' "$T/m/cut.inc" && sess='t32_tunctl_session(ch)'
	$CC -O1 -w $2 "-DSESSION(ch)=$sess" -I"$T/m" -o "$T/m/t" \
		"$here/t32_af_session_2388_host.c" 2>"$T/m/err" || { echo "$F: host model does not build"; head -5 "$T/m/err"; return 2; }
	"$T/m/t"
}
run() {
	for x in -DT32_BUILD -DTX_ISP_T33; do
		model "$1" "$x" || { echo "$F: session model failed ($x)"; return 1; }
	done
	c=$1/t32/tx_isp_t32_core.c; u=$1/t32/tx_isp_t32_tunctl.c; a=$1/t32/tx_isp_t32_ae.c
	awk '/^static long t32_isp_ioctl\(/{f=1} f&&/^\tcase T32_IOC_S_INPUT:/{p=1} p&&/if \(!vi->input_on\) \{/{i=1} p&&i&&/t32_tunctl_session\(\(u32\)\(vi - core\.vi\)\);/{ok=1}
		p&&/^\t\t\t}$/&&i{exit} END{exit !ok}' "$c" || { echo "$F: S_INPUT on does not start a tuning session"; return 1; }
	fn "$u" 'void t32_tunctl_session(u32 ch)' > "$T/s"
	grep -q 't32_tunblk_open(ch);' "$T/s" && grep -q 'WRITE_ONCE(t32_tc_face_pend, false);' "$T/s" \
		|| { echo "$F: the session keeps the old block / face AE sets"; return 1; }
	fn "$1/t32/tx_isp_t32_tunblk.c" 'void t32_tunblk_open(u32 ch)' | grep -A1 'if (tb_log\[i\].ch == ch)' | grep -q 'tb_rec_drop(i);' \
		|| { echo "$F: t32_tunblk_open does not drop the channel's sets"; return 1; }
	fn "$c" 'static void t33_info_show(struct seq_file *m)' | grep -q 't32_tx_os_tisp_g_antiflick(0, af);' \
		|| { echo "$F: /proc does not use the tuning get"; return 1; }
	fn "$c" 'static void t33_info_show(struct seq_file *m)' | grep -q 't33_aec_api_i9j(0, 1, af)' \
		&& { echo "$F: T33 /proc reads the AE past the tuning get"; return 1; }
	awk '/^static int t32_proc_show\(/{p=1} p&&/t33_info_show\(m\);/{ok=1} p&&/^}/{exit} END{exit !ok}' "$c" \
		|| { echo "$F: t32_proc_show does not print the info block"; return 1; }
	for x in 'int t32_aec_attach(const struct t32_ae_blk *b, u8 *S, const u8 *zones, bool keep)' 'int t32_aec_antiflick(u32 ch, u32 get, void *buf)' \
		'int t32_aec_dn_refresh(const u8 *sec, u32 len)'; do
		fn "$a" "$x" | grep -q '^	*aec_af_stat();' || { echo "$F: the AE counters line is not refreshed: $x"; return 1; }
	done
	fn "$a" 'static void aec_af_stat(void)' > "$T/s"
	grep -q 'af_en = t32_st16(aec.b.T, T32_AEA_T_AFEN);' "$T/s" && grep -q 'af_step = t32_ld32(aec.b.R, T32_AEA_ST_AFSTEP);' "$T/s" \
		|| { echo "$F: aec_af_stat does not read the live AE words"; return 1; }
	return 0
}
run "$d" > "$T/out" || { cat "$T/out"; exit 1; }
echo "$F: ok (T32 / T33 session model: bin start, set kept in the session, get = AE; S_INPUT hook; proc)"
[ $mut = 1 ] || exit 0
n=0
for m in 't32/tx_isp_t32_tunctl.c@		WRITE_ONCE(t32_tc_af_pend, false);	/* #1355 */@' \
	't32/tx_isp_t32_tunctl.c@	if (!ch && !READ_ONCE(t32_tc_af_pend) && !t32_tunblk_bin_antiflick(buf))@	if (0)' \
	't32/tx_isp_t32_tunctl.c@	if (!ch && !READ_ONCE(t32_tc_af_pend) && @	if (!ch && ' \
	't32/tx_isp_t32_tunctl.c@	if (!w[0])@	if (0)' \
	't32/tx_isp_t32_tunctl.c@		w[0] = 1;@		;' \
	't32/tx_isp_t32_tunctl.c@	mutex_lock(&t32_tc_lock);\n	for (k@	mutex_lock(\&t32_tc_lock);\n	t32_tc_af_pend = false;\n	for (k' \
	't32/tx_isp_t32_tunblk.c@	c.base = c.tune - (T32_AEA_BASE_AF - T32_AEA_T_AFVAL);\n	t32_aea_get@	c.base = c.tune;\n	t32_aea_get' \
	't32/tx_isp_t32_tunctl.c@		WRITE_ONCE(t32_tc_face_pend, false);@		;' \
	't32/tx_isp_t32_tunctl.c@	t32_tunblk_open(ch);@	;' \
	't32/tx_isp_t32_tunctl.c@	memset(t32_tc[ch].coefft_wb, 0, sizeof(t32_tc[ch].coefft_wb));@	;' \
	't32/tx_isp_t32_tunctl.c@	memset(t32_tc[ch].csccr, 0, sizeof(t32_tc[ch].csccr));@	;' \
	't32/tx_isp_t32_tunctl.c@	memset(t32_tc[ch].osd_block, 0, sizeof(t32_tc[ch].osd_block));@	;' \
	't32/tx_isp_t32_tunctl.c@	memset(t32_tc[ch].draw, 0, sizeof(t32_tc[ch].draw));@	;' \
	't32/tx_isp_t32_core.c@				t32_tunctl_session((u32)(vi - core.vi));@				;' \
	't32/tx_isp_t32_tunblk.c@		if (tb_log[i].ch == ch)\n			tb_rec_drop(i);@		;' \
	't32/tx_isp_t32_ae.c@	aec_af_stat();\n	WRITE_ONCE(aec_ready@	WRITE_ONCE(aec_ready' \
	't32/tx_isp_t32_ae.c@	aec_af_stat();\n	t32_aec_stats.dn_refreshes++;@	t32_aec_stats.dn_refreshes++;'; do
	rm -rf "$T/d"; mkdir -p "$T/d/t32"
	cp "$d"/t32/tx_isp_t32_tunctl.c "$d"/t32/tx_isp_t32_tunblk.c "$d"/t32/tx_isp_t32_core.c "$d"/t32/tx_isp_t32_ae.c "$d"/t32/tx_isp_t32_stats.h "$T/d/t32/"
	f=${m%%@*}; r=${m#*@}; from=${r%%@*}; to=${r#*@}
	python3 -c 'import sys
p, a, b = sys.argv[1:4]
a = a.replace("\\n", "\n"); b = b.replace("\\n", "\n").replace("\\&", "&")
s = open(p).read(); assert a in s, a
open(p, "w").write(s.replace(a, b, 1))' "$T/d/$f" "$from" "$to" 2>/dev/null || { echo "$F: mutation did not apply: $from"; exit 1; }
	run "$T/d" > "$T/out" && { echo "$F: mutation survived: $from"; exit 1; }
	grep -q 'does not build' "$T/out" && { echo "$F: mutant does not build: $from"; exit 1; }
	n=$((n + 1))
done
echo "$F: --mutate ok ($n/17)"
