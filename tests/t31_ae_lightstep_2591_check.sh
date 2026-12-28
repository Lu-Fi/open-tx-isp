#!/bin/sh
# openimp #2591 (beyond vendor): T31 session that goes on from the exposure of a dark scene in a much brighter one.  Closed loop
# of the real ae0_tune2 + driver/common/tx_isp_ae_start.h; the stock law alone must fail.  --mutate: mutants die.
cd "$(dirname "$0")" || exit 2
N=t31_ae_lightstep_2591
T=$(mktemp -d) || exit 2; trap 'rm -rf $T' EXIT
D=$T/driver/t31
fresh() {
	rm -rf $T/driver; mkdir -p $D/linux $D/include
	cp -r ../driver/include ../driver/common $T/driver/; cp ../driver/t31/*.h ../driver/t31/tx_isp_tuning.c $D/; cp ../driver/t31/include/*.h $D/include/
	printf '%s\n' '#include <stdint.h>' 'typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;' \
		'typedef int32_t s32; typedef int64_t s64;' > $D/linux/types.h
	printf '%s\n' 'static inline u64 div64_u64(u64 a, u64 b) { return a / b; }' > $D/linux/math64.h
}
run() {	# 0 pass, 1 fail, 3 no build
	python3 t31_binoracle/extract.py $D/tx_isp_tuning.c $D/t31_extract.h tisp_ae_target_ex '^^/\*\sae0_tune2\s^ae0_tune2' || return 3
	gcc -O1 -std=gnu99 -w -I$D -It31_binoracle -o $T/h t31_ae_lightstep_2591.c 2> $T/cc.log || { head -5 $T/cc.log; return 3; }
	timeout 60 $T/h $1 || return 1
	[ -n "$1" ] && return 0
	awk '/^void tisp_session_open\(void\)$/{p=1} p{print} p&&/^}/{exit}' $D/tx_isp_tuning.c | grep -A1 'if (_ae_reg.data\[0\])' |
		grep -q 'tx_isp_ae_start_arm(&t31_ae_start, T31_AES_HOLD);' || { echo "tisp_session_open does not arm it"; return 1; }
	grep -q 'param == t31_expo_ag && !t31_ae_start.armed && ++unchanged < 32' $D/tx_isp_tuning.c || { echo "the kept exposure is not sent"; return 1; }
}
fresh
if [ "$1" != "--mutate" ]; then
	run || { echo "$N: FAIL"; exit 1; }
	run old > $T/old && { echo "$N: FAIL (the stock law passes too)"; exit 1; }
	grep '^64' $T/old; echo "$N: OK"; exit 0
fi
n=0
m() {	# m <file> <sed>
	fresh; cp $T/driver/$1 $T/before; sed "$2" $T/before > $T/driver/$1
	cmp -s $T/before $T/driver/$1 && { echo "$N: mutation does not apply: $1 $2"; exit 1; }
	run > $T/out 2>&1; r=$?
	[ $r -eq 1 ] || { echo "$N: mutation not caught (rc $r): $1 $2"; exit 1; }
	n=$((n + 1))
}
C=common/tx_isp_ae_start.h; A=t31/tx_isp_tuning.c
m $C 's/if (!s->armed)/if (1)/'
m $C 's/\*num = target;/*num = mean;/'
m $C 's/s->wait = wait;$/s->wait = 0;/'
m $C 's/#define TX_ISP_AES_CUTS	6U/#define TX_ISP_AES_CUTS	1U/'
m $C 's/if (s->cuts || !over || mean \/ 2 < target)/if (1)/'
m $C 's/#define TX_ISP_AES_CLIP	2U/#define TX_ISP_AES_CLIP	400U/'
m $A 's/#define T31_AES_CLIP	190U/#define T31_AES_CLIP	30U/'
m $A 's/#define T31_AES_WAIT	4U/#define T31_AES_WAIT	1U/'
m $A 's/if (act == TX_ISP_AES_SCALE) {/if (0) {/'
m $A '/tx_isp_ae_start_arm(&t31_ae_start/d'
m $A 's/ \&\& !t31_ae_start.armed \&\& ++unchanged/ \&\& ++unchanged/'
echo "$N: $n mutations killed"
