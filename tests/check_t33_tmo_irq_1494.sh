#!/bin/sh
# check_t33_tmo_irq_1494.sh [driver]   (Lu-Fi/openimp#1494)
# Source guard: the T33 runs the vendor's per-frame TMO like tx-isp-t33.ko (tisp_tmo_init: system_irq_func_set
# 9 tisp_tmo_interrupt_static, 42 tisp_tmo_t33_frame_done_interrupt, 11 tisp_tmo_dma_interrupt): system irq 9
# (ISP status bit 9) runs the proven tmoP / tmoQ blocks (statistics, iadam counter, tisp_tmo_tmo_soft_process into
# list 8, tispTmoRefresh) and system irq 42 (frame-done status bit 10) the tmoA frame done every frame, on the same
# refresh byte.  Before #1494 irq 9 was ignored and irq 42 ran once: the soft-process words (the eight 0x7070
# gains of the bin) never reached the hardware.  With MUT=1 one-token mutations of a copy must fail.
d=${1:-$(dirname "$0")/../driver}
hw=$d/t32/tx_isp_t32_hw.c
[ -f "$hw" ] || { echo "usage: $0 [driver]" >&2; exit 2; }
chk() {	# chk FILE: 0 = all wiring present
	f=$1; bad=0
	body() { awk -v F="$2" '$0 ~ "^static .*" F "\\(" && $0 !~ ";$" {p=1} p {print} p && /^}/ {exit}' "$1"; }
	grep -q '#define T33_INT_TMO	(1U << 9)' "$f" || { echo "  irq 9 bit"; bad=1; }
	grep -q '#define T33_MSCA_TMO_FD	(1U << 10)' "$f" || { echo "  irq 42 bit"; bad=1; }
	awk '/if \(sta & T33_INT_TMO\)/ {getline; if ($0 ~ /t33_tmo_isr9\(\);/) ok=1} END {exit !ok}' "$f" || { echo "  ISR does not run irq 9"; bad=1; }
	awk '/if \(msca & T33_MSCA_TMO_FD\)/ {getline; if ($0 ~ /t33_tmo_fd42\(\);/) ok=1} END {exit !ok}' "$f" || { echo "  ISR does not run irq 42"; bad=1; }
	body "$f" t33_tmo_isr9 | grep -q 't33_tmop_irq_static(t33_swg_tmo_info, &t33_tmop_irq_ops, &t33_tmo_iadam, 0);' || { echo "  irq 9 handler"; bad=1; }
	grep -q '.soft_process = t33_tmo_sp' "$f" || { echo "  soft process op"; bad=1; }
	body "$f" t33_tmo_sp | grep -q 't33_tmo_soft_process(t33_g16_tmo_info, t33_bst_cfg_mode, &t33_tmo_fd_refresh, &t33_tmoq_sp_ops, ch);' || { echo "  soft process call"; bad=1; }
	grep -q 'static const struct t33_tmoq_ops t33_tmoq_sp_ops = { .reg_write = tisp_reg_write_t33, .ic_para = t33_g16_tmo_ic };' "$f" || { echo "  soft process ops"; bad=1; }
	body "$f" t33_tmo_fd42 | grep -q '&t33_tmo_fd_mulsensor, &t33_tmo_fd_refresh, 0);' || { echo "  irq 42 frame done"; bad=1; }
	body "$f" t33_tmo_fd42 | grep -q 't33_tmo_frame_done(&t33_tmo_fd_ops, t33_g16_tmo_info, tp, t33_st_isp_init_par_mode\[226\], t33_bst_cfg_mode,' || { echo "  irq 42 frame done args"; bad=1; }
	return $bad
}
chk "$hw" || { echo "check_t33_tmo_irq_1494: FAIL (per-frame TMO of the vendor not wired)"; exit 1; }
if [ -n "$MUT" ]; then
	W=$(mktemp -d); trap 'rm -rf $W' EXIT; nm=0; nf=0
	while IFS='|' read -r a b; do
		[ -n "$a" ] || continue
		python3 -c 'import sys; a,b,p,o=sys.argv[1:5]; t=open(p).read(); sys.exit(1) if a not in t else open(o,"w").write(t.replace(a,b,1))' "$a" "$b" "$hw" $W/hw.c || { echo "check_t33_tmo_irq_1494: mutation text not found: $a"; exit 1; }
		if chk $W/hw.c > /dev/null; then echo "check_t33_tmo_irq_1494: mutation NOT detected: $a"; nf=$((nf + 1)); else nm=$((nm + 1)); fi
	done <<'M'
(1U << 9)	/* system irq 9|(1U << 8)	/* system irq 9
		t33_tmo_isr9();|		(void)0;
		t33_tmo_fd42();|		(void)0;
&t33_tmo_fd_refresh, &t33_tmoq_sp_ops, ch);|&t33_tmo_fd_mulsensor, &t33_tmoq_sp_ops, ch);
.soft_process = t33_tmo_sp|.soft_process = NULL
t33_g16_tmo_info, tp, t33_st_isp_init_par_mode[226]|t33_g16_tmo_info, tp, 1
&t33_tmo_iadam, 0);|&t33_tmo_iadam, 1);
M
	echo "check_t33_tmo_irq_1494: mutations $nm detected, $nf not detected"; [ $nf = 0 ] || exit 1
fi
echo "check_t33_tmo_irq_1494: OK"
