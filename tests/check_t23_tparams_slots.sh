#!/bin/sh
# check_t23_tparams_slots.sh [driver/t23]   (Lu-Fi/openimp#1078)
# Stock pike T23 1.3.0 tx-isp-t23.ko: the *_params_refresh functions copy every IQ array from its own
# tparams slot (REL hi/lo pair, e.g. tiziano_awb_params_refresh @0x1e210: _awb_parameter = tparams + 0x14110,
# cluster/trend status lw 22852/22900(tparams + 0x10000)). The lift had lost the offsets (tparams + 0).
# Full per-copy table: $S/audit/issue1078/vendor_memcpy.txt (vendor_memcpy.py + fix_tparams.py).
d=${1:-$(dirname "$0")/../driver/t23}; c=$d/tx_isp_t23_core.c
[ -f "$c" ] || { echo "usage: $0 [driver/t23]" >&2; exit 2; }
fail=0
fn() { awk -v n="$1" '$0 ~ "^[a-z].*[ *]"n"\\(" && !/;$/ {on=1} on{print} on&&/^}/{exit}' "$c"; }
for f in tiziano_mdns_params_refresh tiziano_ae_params_refresh tisp_msca_params_refresh tiziano_ccm_params_refresh tiziano_awb_params_refresh; do
  b=$(fn $f); [ -n "$b" ] || { echo "check_t23_tparams_slots: $f not found"; fail=1; continue; }
  n=$(echo "$b" | grep -c 'memcpy(.*&tparams[,)]')
  [ "$n" = 0 ] || { echo "check_t23_tparams_slots: $f has $n copies from tparams + 0"; fail=1; }
done
want() { fn $1 | grep -q "$2" || { echo "check_t23_tparams_slots: $1 lacks stock slot: $2"; fail=1; }; }
want tiziano_awb_params_refresh 'memcpy(&_awb_parameter, tparams + 0x14110, 180);'
want tiziano_awb_params_refresh 'memcpy(&_ls_w_lut, tparams + 0x1513c, 2056);'
want tiziano_awb_params_refresh '(tparams + 0x15944)'
want tiziano_awb_params_refresh '(tparams + 0x15974)'
want tiziano_ccm_params_refresh 'memcpy(&tiziano_ccm_a_linear, tparams + 0x1e344, 36);'
want tiziano_ccm_params_refresh 'memcpy(&ccm_ct_list, tparams + 0x1e4d0, 16);'
want tiziano_mdns_params_refresh 'memcpy(&mdns_y_filter_en_array, tparams + 0x202b8, 4);'
want tiziano_ae_params_refresh '_ae_parameter, (void \*)(tparams + 0x13180), 168)'
want tisp_msca_params_refresh 'msca_ch0_scale_paras, (void \*)(tparams + 0x288a0), 32)'
fn awb_interrupt_static | grep -q '&tparams' && { echo "check_t23_tparams_slots: awb_interrupt_static syncs &tparams bytes"; fail=1; }
[ $fail -eq 0 ] && echo "check_t23_tparams_slots: OK"
exit $fail
