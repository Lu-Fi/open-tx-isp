#!/bin/sh
# check_t32_ispinfo_1345.sh [driver/t32]   (Lu-Fi/openimp#1345)
# The T32 /proc/jz/isp/isp-m0 carries the vendor ISP INFO block (tx-isp-t32.ko isp_info_show 0xb5f0c) with
# the Ae / AWB / GIB items: the light-box ISP sampler reads it / again / ISP dgain / EV from
# "AeIntegrationTime :" / "AeAGain :" / "AeIspDGain :" / "ExposureValue :" (as on the vendor stack).
# 1) source: t33_info_show is built and called on T32 too, the T32 branch prints t32_info_ae_awb_gib;
# 2) host: the tx_isp_t32_info.h printers on fake getters, parsed with the sampler's keys.
d=${1:-$(dirname "$0")/../driver/t32}
here=$(dirname "$0")
fail() { echo "check_t32_ispinfo_1345: $1"; exit 1; }
c=$d/tx_isp_t32_core.c; t=$d/tx_isp_t32_tunblk.c
[ -f "$c" ] && [ -f "$t" ] || { echo "usage: $0 [driver/t32]" >&2; exit 2; }
awk '/^static void t33_info_show\(struct seq_file \*m\)/{f=1} END{exit !f}' "$c" || fail "no t33_info_show"
# the definition and the call must not sit inside an #ifdef TX_ISP_T33 block
awk '/^#if/{d++; t[d]=($0 ~ /^#ifdef TX_ISP_T33/)} /^#else/{t[d]=0} /^#endif/{d--}
     /^static void t33_info_show\(/ || /^\tt33_info_show\(m\);/{for(i=1;i<=d;i++) if(t[i]) bad=1}
     END{exit bad}' "$c" || fail "t33_info_show (definition or call) is T33-only"
grep -q '^	t32_info_ae_awb_gib(m, 0);' "$c" || fail "T32 ISP INFO does not print the Ae / AWB / GIB items"
grep -q '^void t32_info_ae_awb_gib(struct seq_file \*m, u32 ch)' "$t" || fail "no t32_info_ae_awb_gib in tunblk"
CC=${CC:-cc}; o=${TMPDIR:-/tmp}/t32_ispinfo_1345.$$
$CC -std=c99 -Wall -Wextra -Werror -O2 -I"$d" -o "$o" "$here/t32_ispinfo_1345_host.c" || fail "host build"
out=$("$o"); rm -f "$o"
v=$(printf '%s\n' "$out" | awk '/^AeIntegrationTime :/{it=$NF} /^AeAGain :/{ag=$NF} /^AeDGain :/{dg=$NF} /^AeIspDGain :/{idg=$NF} /^ExposureValue :/{ev=$NF} END{printf "it=%s ag=%s dg=%s idg=%s el=%s", it, ag, dg, idg, ev}')
[ "$v" = "it=1350 ag=32768 dg=1024 idg=4096 el=172800" ] || fail "sampler parse: $v"
for k in 'AeShortMaxIspDGain : 0' 'TotalGainDbShort : 0' 'AWBColorTemperature : 2711' 'GIB Short IR : 261' 'AWBGlobal R/G : 189' 'AWBWeighted R/G : 207'; do
	printf '%s\n' "$out" | grep -qF "$k" || fail "missing vendor line '$k'"
done
printf '%s\n' "$out" | grep -q '^AeExpoList : Disable\*\*\*\*\*\*\*\*\* AWB Info' || fail "AeExpoList : Disable must run into the AWB header (vendor)"
n=$(printf '%s\n' "$out" | wc -l)
[ "$n" -eq 88 ] || fail "line count $n != 88 (vendor Ae / AWB / GIB items with HLC / BLC off)"
echo "check_t32_ispinfo_1345: ok ($v)"
