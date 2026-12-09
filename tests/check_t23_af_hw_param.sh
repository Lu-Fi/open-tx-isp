#!/bin/sh
# check_t23_af_hw_param.sh [driver/t23]   (Lu-Fi/openimp#1079)
# Stock pike T23 1.3.0 tx-isp-t23.ko: tiziano_af_set_hardware_param @0x4d114 bases the AF tables on
# stAFParam_Zone (.data+0x34828, our data_98848) and writes 0xb804..0xb8a4 in steps of 4 (0xb828 via
# system_reg_write_af(1, ...)); tisp_af_param_array_set @0x4e0a8 copies with byte offsets (144, 196, ...),
# tisp_af_param_array_get @0x4de04 reads AFParam_PointPos/FvWmean from .data (not tparams).
d=${1:-$(dirname "$0")/../driver/t23}; c=$d/tx_isp_t23_core.c
[ -f "$c" ] || { echo "usage: $0 [driver/t23]" >&2; exit 2; }
fail=0
fn() { awk -v n="$1" '$0 ~ "^[a-z].*[ *]"n"\\(" && !/;$/ {on=1} on{print} on&&/^}/{exit}' "$c"; }
hw=$(fn tiziano_af_set_hardware_param)
[ -n "$hw" ] || { echo "check_t23_af_hw_param: tiziano_af_set_hardware_param not found"; exit 1; }
echo "$hw" | grep -q 'sclk_name' && { echo "check_t23_af_hw_param: AF tables still based on sclk_name (18 KiB out of bounds)"; fail=1; }
seq=$(echo "$hw" | grep -o 'system_reg_write\(_af(1,\|(\) *0xb[0-9a-f]*' | grep -o '0xb[0-9a-f]*' | tr '\n' ' ')
want=$(i=$((0xb804)); while [ $i -le $((0xb8a4)) ]; do printf '0x%x ' $i; i=$((i + 4)); done)
[ "$seq" = "$want" ] || { echo "check_t23_af_hw_param: register sequence differs from stock 0xb804..0xb8a4: $seq"; fail=1; }
echo "$hw" | grep -q 'system_reg_write_af(1, 0xb828,' || { echo "check_t23_af_hw_param: 0xb828 not written via system_reg_write_af(1, ...)"; fail=1; }
fn tisp_af_param_array_set | grep -q 'const unsigned char \*sv1' || { echo "check_t23_af_hw_param: tisp_af_param_array_set offsets not byte offsets (x4 scaling)"; fail=1; }
fn tisp_af_param_array_get | grep -q '&tparams' && { echo "check_t23_af_hw_param: tisp_af_param_array_get still reads tparams"; fail=1; }
[ $fail -eq 0 ] && echo "check_t23_af_hw_param: OK"
exit $fail
