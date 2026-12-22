#!/bin/sh
# check_t31_ae_restart_1473.sh [driver/t31]   (openimp #1473)
# Stock tiziano_ae_params_refresh (tx-isp-t31.ko) reloads _ae_result, _ae_stat and _ae_wm_q from the bin at every
# tiziano_ae_init (skip flag only for the day/night bank refresh), and stock ae0_tune2 starts its EV from
# _ae_result (param_6 = IspAeTuneParam[5]) and runs the luma FIFO in _ae_wm_q (param_9 = IspAeTuneParam[8]),
# with no FIFO fill on the first frame.  Our solver carried the last stream's requested tuple (_ae_reg[0],
# ae0_req_ag / ae0_req_dg) and a private never-reset FIFO, so each streamer restart started where the last stream
# stopped and the AE landed on a different gain per restart (light box: open again 7/9, stock always 7).
d=${1:-$(dirname "$0")/../driver/t31}; t=$d/tx_isp_tuning.c
[ -f "$t" ] || { echo "usage: $0 [driver/t31]" >&2; exit 2; }
fail=0
ref=$(awk '/^int tiziano_ae_params_refresh\(void\)$/{on=1} on{print} on&&/^}/{exit}' "$t")
seed=$(echo "$ref" | awk '/if \(data_a0de8 == 0\) \{/{on=1} on{print} on&&/^        \}/{exit}')
[ -n "$seed" ] || { echo "check_t31_ae_restart_1473: no stream-start seed branch in tiziano_ae_params_refresh"; exit 1; }
for v in '_ae_result, p + TPARAMS_OFF_AE_RESULT' '_ae_stat,  p + TPARAMS_OFF_AE_STAT' '_ae_wm_q,  p + TPARAMS_OFF_AE_WM_Q'; do
	echo "$seed" | grep -qF "$v" || { echo "check_t31_ae_restart_1473: seed branch misses memcpy($v)"; fail=1; }
done
echo "$seed" | grep -qF '_ae_reg.data[0] = _ae_result.data[0];' || { echo "check_t31_ae_restart_1473: stream start keeps the last IT (_ae_reg[0] not seeded from _ae_result)"; fail=1; }
echo "$seed" | grep -qF 'ae0_req_ag = _ae_result.data[1];' || { echo "check_t31_ae_restart_1473: stream start keeps the last requested AG"; fail=1; }
echo "$seed" | grep -qF 'ae0_req_dg = _ae_result.data[2];' || { echo "check_t31_ae_restart_1473: stream start keeps the last requested DG"; fail=1; }
grep -qE '^#define ae0_ev_fifo \(_ae_wm_q\.data\)$' "$t" || { echo "check_t31_ae_restart_1473: the solver FIFO is not the bin-seeded _ae_wm_q"; fail=1; }
grep -qE '^static uint32_t ae0_ev_fifo\[' "$t" && { echo "check_t31_ae_restart_1473: private never-reset luma FIFO still declared"; fail=1; }
lum=$(awk '/^static uint32_t ae0_tune2_luma\(const struct ae0_tune \*t\)$/{on=1} on{print} on&&/^}/{exit}' "$t")
echo "$lum" | grep -q 'ae0_ev_fifo\[i\] = t->sample;' && { echo "check_t31_ae_restart_1473: first frame overwrites the seeded FIFO (stock does not)"; fail=1; }
ini=$(awk '/^static void ae0_tune2_init\(struct ae0_tune \*t, uint32_t wmean, uint32_t sample\)$/{on=1} on{print} on&&/^}/{exit}' "$t")
echo "$ini" | grep -qF 't->cur_it = _ae_reg.data[0];' && echo "$ini" | grep -qF 't->cur_ag = ae0_req_ag;' || { echo "check_t31_ae_restart_1473: ae0_tune2_init no longer reads the seeded tuple"; fail=1; }
[ $fail -eq 0 ] && echo "check_t31_ae_restart_1473: OK"
exit $fail
