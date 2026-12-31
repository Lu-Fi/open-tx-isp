#!/bin/sh
# openimp #2591 (beyond vendor): T31 session that goes on from the exposure of a dark scene in a much brighter one.  Closed loop
# of the real ae0_tune2 + driver/common/tx_isp_ae_start.h; the stock law alone must fail.  --mutate: mutants die.
cd "$(dirname "$0")" || exit 2
N=t31_ae_lightstep_2591
T=$(mktemp -d) || exit 2; trap 'rm -rf $T' EXIT
D=$T/driver/t31
fresh() {
	rm -rf $T/driver; mkdir -p $D/linux $D/include
	cp -r ../driver/include ../driver/common $T/driver/; cp ../driver/t31/*.h ../driver/t31/tx_isp_tuning.c ../driver/t31/tx_isp_module.c $D/; cp ../driver/t31/include/*.h $D/include/
	printf '%s\n' '#include <stdint.h>' 'typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;' \
		'typedef int32_t s32; typedef int64_t s64;' > $D/linux/types.h
	printf '%s\n' 'static inline u64 div64_u64(u64 a, u64 b) { return a / b; }' > $D/linux/math64.h
}
run() {	# 0 pass, 1 fail, 3 no build
	python3 t31_binoracle/extract.py $D/tx_isp_tuning.c $D/t31_extract.h tisp_ae_target_ex '^^/\*\sae0_tune2\s^ae0_tune2' &&
		python3 t31_binoracle/extract.py $D/tx_isp_tuning.c $D/t31_expo.h tisp_session_expo tisp_session_off || return 3
	gcc -O1 -std=gnu99 -w -I$D -It31_binoracle -o $T/h t31_ae_lightstep_2591.c 2> $T/cc.log || { head -5 $T/cc.log; return 3; }
	timeout 60 $T/h $1 || return 1
	[ -n "$1" ] && return 0
	awk '/^void tisp_session_open\(void\)$/{p=1} p{print} p&&/^}/{exit}' $D/tx_isp_tuning.c | grep -A1 'if (_ae_reg.data\[0\])' |
		grep -q 'tx_isp_ae_start_arm(&t31_ae_start, T31_AES_HOLD);' || { echo "tisp_session_open does not arm it"; return 1; }
	grep -q 'param == t31_expo_ag && !t31_ae_start.armed && ++unchanged < 32' $D/tx_isp_tuning.c || { echo "the kept exposure is not sent"; return 1; }
	# sent after the mode table (core init) and before the stream-on
	awk '/^static int sensor_subdev_video_s_stream\(.*enable\)$/{p=1} p{print} p&&/^}/{exit}' $D/tx_isp_module.c |
		awk '/if \(tisp_session_expo\(\)\)/{a=NR} /tx_isp_t31_expo_flush\(\);/{b=NR} /flush_work\(&sensor_expo_work\);/{c=NR} /^        } else {$/{e=NR} /^            tisp_session_off\(\);$/{f=NR} /video->s_stream\(stored/{d=NR}
		END{exit !(a&&a<b&&b<c&&c<e&&f==e+1&&f<d)}' || { echo "the session exposure is not sent before the stream-on, or the stream-off is not noted"; return 1; }
}
fresh
if [ "$1" != "--mutate" ]; then
	run || { echo "$N: FAIL"; exit 1; }
	run old > $T/old && { echo "$N: FAIL (the stock law passes too)"; exit 1; }
	grep '^64' $T/old; echo "$N: OK"; exit 0
fi
run > /dev/null || { echo "$N: FAIL (base)"; exit 1; }
n=0
m() {	# m <file> <sed>
	fresh; cp $T/driver/$1 $T/before; sed "$2" $T/before > $T/driver/$1
	cmp -s $T/before $T/driver/$1 && { echo "$N: mutation does not apply: $1 $2"; exit 1; }
	run > $T/out 2>&1; r=$?
	[ $r -eq 1 ] || { echo "$N: mutation not caught (rc $r): $1 $2"; exit 1; }
	n=$((n + 1))
}
C=common/tx_isp_ae_start.h; A=t31/tx_isp_tuning.c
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
	m $C 's/ \&\& s->kept \/ \*den \* target > s->brief//'
}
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
m $C 's/if (!s->armed || s->cuts || !lines || kept \/ TX_ISP_AES_NIGHT <= lines)/if (1)/'
m $C 's/#define TX_ISP_AES_NIGHT	8U/#define TX_ISP_AES_NIGHT	80U/'
m $C 's/ev = s->probe \* target/ev = s->probe * 4 * target/'
m $C 's/if (!target || ev + ev \/ 2 >= s->kept) {/if (0) {/; s/if (mean == 1 \&\& !TX_ISP_AES_CLIMB) {/if (0) {/'
m $C 's/return s->kept;/return ev;/'
m $C 's/s->probe = 0;$/;/'
m $A 's/if (!tisp_ae_manual_active() \&\&$/if (/'
m $A 's/if (!max || max > it)/if (1)/'
m $A 's/^		data_a0e04 = 1;		.*//'
m $A 's/t31_ae_dg_regs(q, _ae_reg.data\[2\]);/;/'
m t31/tx_isp_module.c 's/if (tisp_session_expo()) {/if (0) {/'
m t31/tx_isp_module.c 's/^                flush_work(&sensor_expo_work);$/;/'
m t31/tx_isp_module.c 's/^            tisp_session_off();$/;/'
pause_mutants
# a short start that ends before its first statistics
m $C 's/^	s->open = s->armed .*//'
m $C 's/if (s->quick \&\& !open) {/if (s->quick) {/'
m $C 's/^		kept = open;$/		;/'
# openimp #2627: a setting in the first runs
m $A 's/t.ev != t.new_ev || data_a0df8 != 0 || data_a0dfc == 0/t.ev != t.new_ev/'
m $A 's/^    if (data_a0df4 == 1)$/    if (0)/'
echo "$N: $n mutations killed"
