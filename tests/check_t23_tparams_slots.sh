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
for f in tiziano_mdns_params_refresh tisp_msca_params_refresh tiziano_ccm_params_refresh tiziano_awb_params_refresh; do
  b=$(fn $f); [ -n "$b" ] || { echo "check_t23_tparams_slots: $f not found"; fail=1; continue; }
  n=$(echo "$b" | grep -c 'memcpy(.*&tparams[,)]')
  [ "$n" = 0 ] || { echo "check_t23_tparams_slots: $f has $n copies from tparams + 0"; fail=1; }
done
# the block structs (tx_isp_t23_blocks.h) carry the offsets since #1288 round 2: the first field sits at the declared base
hdr() { grep -qF "$1" "$d/tx_isp_t23_blocks.h" || { echo "check_t23_tparams_slots: header lacks: $1"; fail=1; }; }
want() { fn $1 | grep -q "$2" || { echo "check_t23_tparams_slots: $1 lacks stock slot: $2"; fail=1; }; }
want tiziano_awb_params_refresh 'struct t23_awb_tuning \*)(tparams + 0x14110)'
hdr 'offsetof(struct t23_awb_tuning, _ls_w_lut) == 0x102c'
want tiziano_awb_params_refresh '(tparams + 0x15944)'
want tiziano_awb_params_refresh '(tparams + 0x15974)'
want tiziano_ccm_params_refresh 'struct t23_ccm_tuning \*)(tparams + 0x1e330)'
hdr 'offsetof(struct t23_ccm_tuning, tiziano_ccm_a_linear) == 0x14'
hdr 'offsetof(struct t23_ccm_tuning, ccm_ct_list) == 0x1a0'
want tiziano_mdns_params_refresh 'struct t23_mdns_tuning \*)(tparams + 0x202b8)'
# AE: the compiled refresh is LA_tiziano_ae_params_refresh (tx_isp_t23_ae_oem.inc; the core.c copy was dead, #1530):
# every block copy goes through T23_AE_BLOCK = tparams + 0x13180 + field offset (stock 0x487bc)
a=$d/tx_isp_t23_ae_oem.inc
grep -qF '#define T23_AE_BLOCK(dst, off, len) memcpy((void *)(dst), tparams + 0x13180 + (off), (len))' "$a" || { echo "check_t23_tparams_slots: T23_AE_BLOCK lacks stock slot tparams + 0x13180"; fail=1; }
b=$(awk '/^static noinline uint64_t LA_tiziano_ae_params_refresh\(.*\)$/ {on=1} on{print} on&&/^}/{exit}' "$a")
[ -n "$b" ] || { echo "check_t23_tparams_slots: LA_tiziano_ae_params_refresh not found"; fail=1; }
n=$(echo "$b" | grep -c 'T23_AE_BLOCK(oem_'); [ "$n" = 34 ] || { echo "check_t23_tparams_slots: LA_tiziano_ae_params_refresh has $n of 34 stock block copies"; fail=1; }
echo "$b" | grep -q 'memcpy\|tparams' && { echo "check_t23_tparams_slots: LA_tiziano_ae_params_refresh copies outside T23_AE_BLOCK"; fail=1; }
want tisp_msca_params_refresh 'struct t23_msca_tuning \*)(tparams + 0x288a0)'
fn awb_interrupt_static | grep -q '&tparams' && { echo "check_t23_tparams_slots: awb_interrupt_static syncs &tparams bytes"; fail=1; }
[ $fail -eq 0 ] && echo "check_t23_tparams_slots: OK"
exit $fail
