#!/bin/sh
# check_t32_lows_2184.sh [driver dir]   (Lu-Fi/openimp #2184)
# T32 / T33: IPC / LDC memory checked before its address goes to the DMA, MSCA output selector 3 refused, several
# openers of /dev/offline_ldc, no page allocation in the locked channel stop, ISP error status counted and reported, the
# CSC mode in the DQBUF answer, a cut RAW snapshot waits for the VIC.  Real functions on the host as T32 and as
# T33 build; every mutant must fail.
D=${1:-$(dirname "$0")/../driver}/t32; N=t32_lows_2184
CC=${CC:-cc}; HOST=$(dirname "$0")/t32_lows_2184_host.c
[ -f "$D/tx_isp_t32_core.c" ] || { echo "usage: $0 [driver dir]" >&2; exit 2; }
T=$(mktemp -d) || exit 1
trap 'rm -rf "$T"' EXIT
body() { awk -v s="$2" 'index($0, s) == 1 && !/;$/ {on = 1} on {print} on && /^}/ {exit}' "$1"; }
run() { # <dir> <tag>; rc 2 = does not build
	{ grep '^#define T32_MSCA_OUTPUTS' "$1/tx_isp_t32_tunctl.c"; body "$1/tx_isp_t32_core.c" 'static bool t32_ipc_mem_ok('
	for f in g s; do body "$1/tx_isp_t32_tunctl.c" "int t32_tx_os_tisp_${f}_hv_flip("; done
	body "$1/tx_isp_t32_snapldc.c" 'static int t32_ldc_open('; body "$1/tx_isp_t32_snapldc.c" 'static int t32_ldc_release('
	awk '/^static u32 t32_isp_errs/ {on = 1} on {print} on && /^#endif/ {exit}' "$1/tx_isp_t32_hw.c"
	for f in 'static void t32_isp_err_count(' 'void t32_isp_err_show(' 'u32 t32_hw_csc_mode('; do body "$1/tx_isp_t32_hw.c" "$f"; done
	echo '#ifndef TX_ISP_T33'; awk '/^#define T32_VIC_MDMA_CTRL/ {on = 1} on && /^#endif/ {exit} on {print}' "$1/tx_isp_t32_snapldc.c"; echo '#endif'
	echo '#ifdef TX_ISP_T33'; body "$1/tx_isp_t32_hw.c" 'static bool t33_msca_list_stop_begin('; echo '#endif'; } >"$T/bodies.h"
	for b in '-DLUTS=0' '-DLUTS=12 -DTX_ISP_T33'; do
		$CC -O1 -w $b -I"$T" "$HOST" -o "$T/$2" 2>"$T/$2.err" || return 2
		timeout 10 "$T/$2" >"$T/$2.log" 2>&1 || return 1
	done
	# the check sits in front of the use, the last close clears the IVDC clock word
	awk '/case T32_IOC_SET_ISP_IPC_MEM_INFO:/ {on = 1} on && /t32_ipc_mem_ok\(t32_ipc_mem_need\(vi\), bi.word1, bi.size\)/ {k = NR}
		on && /vi->ipc_mem_pa = / {exit !(k && k < NR)}' "$1/tx_isp_t32_core.c" || return 1
	body "$1/tx_isp_t32_core.c" 'static long t32_ldc_online_probe(' | awk '/bi.word0 = first;/ {f = 1} f && /t32_free\(&bi\);/ {k = 1} END {exit !k}' || return 1
	# the callers: error status in the interrupt, rows in the info page, the CSC mode in the DQBUF answer
	body "$1/tx_isp_t32_hw.c" 'static irqreturn_t t32_isp_irq(' | tr -d '\n\t' | grep -q 'if (sta2)t32_isp_err_count(sta2);' || return 1
	grep -q '^	t32_isp_err_seen = 0;' "$1/tx_isp_t32_hw.c" && grep -q '^	t32_isp_err_show(m);' "$1/tx_isp_t32_core.c" || return 1
	body "$1/tx_isp_t32_fs.c" 'static int t32_fs_dqbuf(' | grep -q '^	w\[20\] = t32_hw_csc_mode() & 0xf;' || return 1
	body "$1/tx_isp_t32_ivdcdrv.c" 'void t32_ivdc_unlive(' | grep -q '^	iv.d98b4 = 0;'
}
run "$D" ok || { echo "$N: FAIL"; head -6 "$T/ok.log" "$T/ok.err" 2>/dev/null; exit 1; }
n=0
mut() { # <name> <file> <sed>
	n=$((n + 1)); rm -rf "$T/d"; mkdir "$T/d"
	for f in core tunctl snapldc hw ivdcdrv fs; do cp "$D/tx_isp_t32_$f.c" "$T/d/"; done
	sed -i "$3" "$T/d/tx_isp_t32_$2.c"
	cmp -s "$D/tx_isp_t32_$2.c" "$T/d/tx_isp_t32_$2.c" && { echo "$N: mutant $1 did not apply"; exit 1; }
	run "$T/d" "m$n"; r=$?
	[ $r = 1 ] || { echo "$N: mutant $1 survived or does not build (rc $r)"; exit 1; }
}
mut no-size core '/^static bool t32_ipc_mem_ok/,/^}/s/ && size >= need//'
mut no-addr core '/^static bool t32_ipc_mem_ok/,/^}/s/pa && size/size/'
mut no-wrap core '/^static bool t32_ipc_mem_ok/,/^}/s/ && pa + need > pa//'
mut need-zero core '/^static bool t32_ipc_mem_ok/,/^}/s/!need || //'
mut unchecked core 's/ && !t32_ipc_mem_ok(.*/ \&\& 0) {/'
mut lut-leak core 's/^					t32_free(&bi);//'
mut selector tunctl 's/^\(	if ((\*f & 3) >\)= T32_MSCA_OUTPUTS)/\1 T32_MSCA_OUTPUTS)/'
mut open-resets snapldc '/^static int t32_ldc_open/,/^}/s/if (!ldc_users++) {/ldc_users++; {/'
mut close-early snapldc '/^static int t32_ldc_release/,/^}/s/	if (--ldc_users)/	if (--ldc_users \&\& 0)/'
mut alloc-locked hw '/^static bool t33_msca_list_stop_begin/,/^}/s/	u32 \*l, b = /	u32 *l = t33_mod_buf(T33_MOD_MSCA), b = /'
mut clock-word ivdcdrv 's/^	iv.d98b4 = 0;.*//'
mut err-every hw '/^static void t32_isp_err_count/,/^}/s/^	t32_isp_err_seen |= err;//'
mut err-quiet hw 's/^#define T32_ERR_QUIET	0x8000/#define T32_ERR_QUIET	0/'
mut err-bits hw '/^static void t32_isp_err_count/,/^}/s/err & 0x20/err \& 0x10/'
mut err-uncounted hw 's/^		t32_isp_err_count(sta2);//'
mut err-rows core '/^	t32_isp_err_show(m);/d'
mut csc-fixed fs 's/^	w\[20\] = .*/	w[20] = 2;/'
mut csc-word hw '/^u32 t32_hw_csc_mode/,/^}/s/+ 36/+ 32/'
mut snap-early snapldc 's/ && ACCESS_ONCE(snap.busy); i++/ \&\& 0; i++/'
mut snap-done snapldc 's/^		snap.busy = 0;.*/		;/'
mut snap-busy snapldc 's/^	snap.busy = 1;//'
echo "$N: PASS ($n mutants killed)"
