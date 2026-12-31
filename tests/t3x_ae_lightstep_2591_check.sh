#!/bin/sh
# openimp #2591 (beyond vendor): T32 / T33 stream with the kept exposure of a dark scene in a much brighter one.  Closed loop
# of the real tune functions + driver/common/tx_isp_ae_start.h; the stock law alone must fail.  --mutate: mutants die.
cd "$(dirname "$0")" || exit 2
N=t3x_ae_lightstep_2591
T=$(mktemp -d) || exit 2; trap 'rm -rf $T' EXIT
D=$T/driver
fresh() { rm -rf $D; mkdir -p $D/t32 $D/common $D/t33; cp ../driver/t32/*.h $D/t32/; cp ../driver/common/*.h $D/common/; cp ../driver/t33/tx_isp_t33_aec.c $D/t33/; cp ../driver/t32/tx_isp_t32_ae.c ../driver/t32/tx_isp_t32_core.c ../driver/t32/tx_isp_t32_tisp.c $D/t32/; }
run() {	# run [old]: 0 = pass on both SoCs, 1 = fail, 3 = no build
	for s in -DTX_ISP_T33 -DT32_HOST; do
		gcc -O1 -std=gnu99 -w $s -I$D -o $T/h t3x_ae_lightstep_2591.c -lm 2> $T/cc.log || { head -5 $T/cc.log; return 3; }
		timeout 60 $T/h $1 || { [ -z "$1" ] && return 1; continue; }
		[ -n "$1" ] && return 0
	done
	[ -z "$1" ] || return 1
	# sent between the sensor's stream-on and the start of the ISP; the unit keeps the state only for a kept exposure
	awk '/^static int t32_sensor_stream\(/{p=1} p{print} p&&/^}/{exit}' $D/t32/tx_isp_t32_core.c |
		awk '/ret = stream\(vi->sd/{if(!a)a=NR} /t32_ae_session_expo\(vi->width, vi->height\);/{b=NR} /t32_hw_stream_on\(\);/{c=NR}
		END{exit !(a&&a<b&&b<c)}' || { echo "the exposure is not sent before the ISP starts"; return 1; }
	for f in t32/tx_isp_t32_ae.c t33/tx_isp_t33_aec.c; do
		grep -A1 '^	if (!keep)$' $D/$f | grep -q '^		t32_aes.armed = 0;$' && grep -q 'v = t32_ae_start_expo(' $D/$f &&
			grep -A1 '^	if (v)$' $D/$f | grep -q 'usleep_range(us, us + 1000);' && grep -q 'if (v && !t32_core_sensor_expo(v))' $D/$f && grep -q 't32_core_sensor_alloc_again(0, &again);' $D/$f &&
			grep -q 'tx_isp_ae_start_off(&t32_aes, jiffies);' $D/$f && grep -q 'T3[23]_AEC_HOLD, jiffies, HZ);' $D/$f &&
			grep -q '^#include "tx_isp_t32_aestart.h"$' $D/$f || { echo "$f: not wired"; return 1; }
	done
	grep -A1 '^		if (vi->streaming) {$' $D/t32/tx_isp_t32_core.c | grep -q '^			t32_ae_session_off();' || { echo "the stream-off is not noted"; return 1; }
	grep -q 't32_aec_start_expo(&ae_last, width, height);' $D/t32/tx_isp_t32_tisp.c || { echo "T32: not called"; return 1; }
	# the digital gain registers of the last stream
	[ $(grep -c 't32_hw_wr(T32_AE_REG_[AB], t32_ae_pair(t32_ld32(b->R, 588)));' $D/t32/tx_isp_t32_ae.c) = 2 ] ||
		{ echo "T32: digital gain not written"; return 1; }
}
fresh
if [ "$1" != "--mutate" ]; then
	run || { echo "$N: FAIL"; exit 1; }
	run old > $T/old && { echo "$N: FAIL (the stock law passes too)"; exit 1; }
	grep '^380' $T/old; echo "$N: OK"; exit 0
fi
run > /dev/null || { echo "$N: FAIL (base)"; exit 1; }
n=0
m() {	# m <file> <sed>
	fresh; cp $D/$1 $T/before; sed "$2" $T/before > $D/$1
	cmp -s $T/before $D/$1 && { echo "$N: mutation does not apply: $1 $2"; exit 1; }
	run > $T/out 2>&1; r=$?
	[ $r -eq 1 ] || { echo "$N: mutation not caught (rc $r): $1 $2"; exit 1; }
	n=$((n + 1))
}
C=common/tx_isp_ae_start.h; A=t32/tx_isp_t32_aestart.h
pause_mutants() {	# the pause rule (common header)
	m $C 's/s->quick = .*/s->quick = 1;/'
	m $C 's/s->quick = .*/s->quick = 0;/'
	m $C 's/now - s->off <= (unsigned long)/(long)now <= (long)s->off + (long)/'
	m $C 's/now - s->off <= (unsigned long)/now <= s->off + (unsigned long)/'
	m $C 's/now - s->off <= (unsigned long)TX_ISP_AES_PAUSE/now - s->off < (unsigned long)TX_ISP_AES_PAUSE/'
	m $C 's/s->quick = s->off_valid \&\& /s->quick = /'
	m $C 's/^	if (!s->live)$/	if (0)/'
	m $C 's/if (s->brief \&\& /if (0 \&\& /'
	m $C 's/^	s->brief = 0;$//'
	m $C 's/ \&\& mean - mean \/ 8 >= clip//'
}
m $C 's/if (!s->armed)/if (1)/'
m $C 's/\*num = target;/*num = mean;/'
m $C 's/s->wait = wait;$/s->wait = 0;/'
m $C 's/#define TX_ISP_AES_CLIP	2U/#define TX_ISP_AES_CLIP	400U/'
m $C 's/#define TX_ISP_AES_CUTS	6U/#define TX_ISP_AES_CUTS	1U/'
m $C 's/^	s->open = s->armed .*//'
m $C 's/if (s->quick \&\& !open) {/if (s->quick) {/'
m $A 's/if (ch)/if (!ch)/'
m $A 's/#define T32_AE_START_ON(ch) .*/#define T32_AE_START_ON(ch) 0/'
m $A 's/T32_AES_CLIP	160U/T32_AES_CLIP	30U/'
m $A 's/R, 624)/R, 636)/'
for f in t32/tx_isp_t32_aefu.h t32/tx_isp_t33_aealg.h; do
	m $f 's/if (i == TX_ISP_AES_HOLD \&\& \*eflag == 1 /if (i == TX_ISP_AES_HOLD /'
	m $f 's/W = i == TX_ISP_AES_SCALE ? o->ev->div64(sh2, up, r) : one;/W = one;/'
	m $f 's/^		tgt = cur;$/		tgt = 0; W = one \/ 3; goto apply;/'
	m $f 's/ \&\& \*eflag == 1 \&\& R\[1285\] == 0)/ \&\& *eflag == 1)/'	# openimp #2627: a setting in the first runs
	m $f 's/if (T32_AE_START_ON(ch) \&\& R\[1285\]) {/if (0) {/'
done
for f in t32/tx_isp_t32_ae.c t33/tx_isp_t33_aec.c; do
	m $f '/^		t32_aes.armed = 0;$/d'
	m $f 's/if (v \&\& !t32_core_sensor_expo(v))/if (0)/'
done
m t32/tx_isp_t32_ae.c '/t32_hw_wr(T32_AE_REG_B, t32_ae_pair(t32_ld32(b->R, 588)));/d'
m t32/tx_isp_t32_core.c '/t32_ae_session_expo(vi->width/d'
m $A 's/#define TX_ISP_AES_NIGHT	4U/#define TX_ISP_AES_NIGHT	800U/'
m $A 's/#define TX_ISP_AES_CLIMB	1/#define TX_ISP_AES_CLIMB	0/'
m $A 's/#define T32_AES_SHORT	2U/#define T32_AES_SHORT	1U/'
m $A 's/#define TX_ISP_AES_NIGHT	4U/#define TX_ISP_AES_NIGHT	8U/'
m $C 's/s->probe = 0;$/;/'
m $A 's/if (t32_aes.probe) {/if (0) {/'
m $A 's/\*den = t32_aes.probe;/*den = 1;/'
m $A 's/for (i = 0; i < 10; i++)/for (i = 0; i < 1; i++)/'
m $A 's/for (i = 208; i < 368; i += 4)/for (i = 208; i < 288; i += 4)/'
m $A 's/k->key\[0\] != width/0/'
m $A 's/return lines | again << 16;/return expo;/'
m $A 's/^	t32_aes.armed = 0;$//'
m t32/tx_isp_t32_core.c '/^			t32_ae_session_off();/d'
m $A '/^	tx_isp_ae_start_on(/d'
m $A 's/ \* (fps \& 0xffff) : 0;/ : 0;/'
m t33/tx_isp_t33_aec.c '/^		usleep_range(us, us + 1000);$/d'
pause_mutants
echo "$N: $n mutations killed"
