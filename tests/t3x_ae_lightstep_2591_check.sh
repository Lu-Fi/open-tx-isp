#!/bin/sh
# openimp #2591 (beyond vendor): T32 / T33 stream with the kept exposure of a dark scene in a much brighter one.  Closed loop
# of the real tune functions + driver/common/tx_isp_ae_start.h; the stock law alone must fail.  --mutate: mutants die.
cd "$(dirname "$0")" || exit 2
N=t3x_ae_lightstep_2591
T=$(mktemp -d) || exit 2; trap 'rm -rf $T' EXIT
D=$T/driver
fresh() { rm -rf $D; mkdir -p $D/t32 $D/common $D/t33; cp ../driver/t32/*.h $D/t32/; cp ../driver/common/*.h $D/common/; cp ../driver/t33/tx_isp_t33_aec.c $D/t33/; cp ../driver/t32/tx_isp_t32_ae.c $D/t32/; }
run() {	# run [old]: 0 = pass on both SoCs, 1 = fail, 3 = no build
	for s in -DTX_ISP_T33 -DT32_HOST; do
		gcc -O1 -std=gnu99 -w $s -I$D -o $T/h t3x_ae_lightstep_2591.c -lm 2> $T/cc.log || { head -5 $T/cc.log; return 3; }
		timeout 60 $T/h $1 || { [ -z "$1" ] && return 1; continue; }
		[ -n "$1" ] && return 0
	done
	[ -z "$1" ] || return 1
	# both units arm it for a kept exposure and include the hook before the tune
	for f in t32/tx_isp_t32_ae.c t33/tx_isp_t33_aec.c; do
		grep -q 'tx_isp_ae_start_arm(&t32_aes, T3[23]_AEC_HOLD);' $D/$f && grep -q '^	t32_aes.armed = 0;$' $D/$f &&
			grep -q '^#include "tx_isp_t32_aestart.h"$' $D/$f || { echo "$f: not wired"; return 1; }
	done
}
fresh
if [ "$1" != "--mutate" ]; then
	run || { echo "$N: FAIL"; exit 1; }
	run old > $T/old && { echo "$N: FAIL (the stock law passes too)"; exit 1; }
	grep '^380' $T/old; echo "$N: OK"; exit 0
fi
n=0
m() {	# m <file> <sed>
	fresh; cp $D/$1 $T/before; sed "$2" $T/before > $D/$1
	cmp -s $T/before $D/$1 && { echo "$N: mutation does not apply: $1 $2"; exit 1; }
	run > $T/out 2>&1; r=$?
	[ $r -eq 1 ] || { echo "$N: mutation not caught (rc $r): $1 $2"; exit 1; }
	n=$((n + 1))
}
C=common/tx_isp_ae_start.h; A=t32/tx_isp_t32_aestart.h
m $C 's/if (!s->armed)/if (1)/'
m $C 's/\*num = target;/*num = mean;/'
m $C 's/s->wait = wait;$/s->wait = 0;/'
m $C 's/#define TX_ISP_AES_CLIP	2U/#define TX_ISP_AES_CLIP	400U/'
m $C 's/#define TX_ISP_AES_CUTS	6U/#define TX_ISP_AES_CUTS	1U/'
m $A 's/if (ch)/if (!ch)/'
m $A 's/T32_AES_CLIP	160U/T32_AES_CLIP	30U/'
m $A 's/R, 624)/R, 636)/'
for f in t32/tx_isp_t32_aefu.h t32/tx_isp_t33_aealg.h; do
	m $f 's/if (i == TX_ISP_AES_HOLD \&\& \*eflag == 1)/if (i == TX_ISP_AES_HOLD)/'
	m $f 's/W = i == TX_ISP_AES_SCALE ? o->ev->div64(sh2, up, r) : one;/W = one;/'
	m $f 's/^		tgt = cur;$/		tgt = 0; W = one \/ 3; goto apply;/'
done
m t32/tx_isp_t32_ae.c '/tx_isp_ae_start_arm(/d'
m t33/tx_isp_t33_aec.c '/tx_isp_ae_start_arm(/d'
m t33/tx_isp_t33_aec.c '/^	t32_aes.armed = 0;$/d'
echo "$N: $n mutations killed"
