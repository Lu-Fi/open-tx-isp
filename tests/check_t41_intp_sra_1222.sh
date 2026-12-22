#!/bin/sh
# check_t41_intp_sra_1222.sh   (openimp #1770 class, T41)
# tisp_simple_intp signed compare + sra (vendor tx-isp-t41.ko 0x18048) and no upper gain limit in the sdns/cdns/ydns/ysp/dmsc/mdns
# interpolators. Host build of t41_intp_sra_1222.c; --mutate re-introduces each deviation and expects a failure.
# Exit 0 = ok, 1 = violation.
T=$(cd "$(dirname "$0")" && pwd)
W=$(mktemp -d) || exit 1
trap 'rm -rf "$W"' EXIT
build() { # $1 = driver tree
	cc -w -Dtypeof=__typeof__ -I"$T/t41_intp_sra_shim" -o "$W/t" "$T/t41_intp_sra_1222.c" 2>&1 && "$W/t" >"$W/out" 2>&1
}
cp -r "$T/../driver" "$W/driver" && mkdir "$W/tests" && cp "$T/t41_intp_sra_1222.c" "$W/tests/" && cp -r "$T/t41_intp_sra_shim" "$W/tests/"
T=$W/tests
build || { cat "$W/out"; echo "check_t41_intp_sra: FAIL on current tree"; exit 1; }
[ "$1" = --mutate ] || { cat "$W/out"; exit 0; }
n=0; alive=0
mut() { # file, sed expr
	n=$((n + 1))
	cp "$W/driver/t41/$1" "$W/orig"
	sed -i "$2" "$W/driver/t41/$1"
	cmp -s "$W/orig" "$W/driver/t41/$1" && { echo "mutant $n did not apply ($1)"; alive=$((alive + 1)); return; }
	build >/dev/null 2>&1 && { echo "mutant $n ALIVE ($1)"; alive=$((alive + 1)); }
	cp "$W/orig" "$W/driver/t41/$1"
}
mut tx_isp_t41_math.c 's/tx_isp_lerp_s32(index, fraction, (const int \*)table/tx_isp_lerp_u32(index, fraction, (const unsigned *)table/'
mut tx_isp_t41_sdns.h 's/strength>255) return -1;/gain>(16U<<16) || strength>255) return -1;/'
mut tx_isp_t41_cdns.h 's/T41_CDNS_STATE_BYTES) return -1;/T41_CDNS_STATE_BYTES || gain>(16U<<16)) return -1;/'
mut tx_isp_t41_ydns.h 's/T41_YDNS_STATE_BYTES) return -1;/T41_YDNS_STATE_BYTES || gain>(16U<<16)) return -1;/'
mut tx_isp_t41_ysp.h 's/T41_YSP_STATE_BYTES) return -1;/T41_YSP_STATE_BYTES || gain>(16U<<16)) return -1;/'
mut tx_isp_t41_dmsc.h 's/ || sharpness > 255)/ || gain > (16U << 16) || sharpness > 255)/'
mut tx_isp_t41_mdns.h 's/T41_MDNS_STATE_BYTES) return -1;/T41_MDNS_STATE_BYTES || gain>(16U<<16)) return -1;/'
echo "check_t41_intp_sra: $n mutants, $alive alive"
[ $alive -eq 0 ]
