#!/bin/sh
# openimp #2591 (beyond vendor): T21 session with the kept exposure of a dark scene in a much brighter one.  Closed loop of
# the real ae_tune2 + driver/common/tx_isp_ae_start.h; the stock law alone must fail the same limits.  --mutate: mutants die.
set -e
cd "$(dirname "$0")"
N=t21_ae_lightstep_2591
T=$(mktemp -d); trap 'rm -rf $T' EXIT
D=../driver/t21
build() {	# build <ae_oem.inc> <ae_start.h> [recovered.c]
	mkdir -p $T/b/x $T/b/common
	cp "$2" $T/b/common/tx_isp_ae_start.h
	python3 - "$1" $T/b/x/t21_ae_tune2.inc "${3:-$D/tx_isp_t21_recovered.c}" $T/b/x/t21_ae_trig.inc <<'PY'
import sys
s = open(sys.argv[1]).read()
d = s.index('/* o32 calls of the 64-bit fixed-point helpers')
e = s.index('static uint64_t L_ae_tune2(uint32_t exp_va, uint32_t ev_list_va, uint32_t unused, uint32_t at_list_va, uint32_t stack_va)\n{', d)
open(sys.argv[2], 'w').write(s[d:s.index('\n}\n', e) + 3])
r = open(sys.argv[3]).read()
f = lambda t, h: t[t.index(h):t.index('\n}\n', t.index(h)) + 3]
open(sys.argv[4], 'w').write(f(r, 'static void t21_ae_comp_refresh(void)\n{') + f(s, 'static uint64_t L_tiziano_ae_compensation_set(uint32_t p0, uint32_t p1, uint32_t p2, uint32_t p3, uint32_t caller_sp)\n{') +
			      f(r, 'int32_t ae_interrupt_static(void)\n{'))
PY
	gcc -O1 -w -no-pie -I$T/b/x -I. -o $T/h t21_ae_lightstep_2591.c -lz
}
build $D/tx_isp_t21_adr_oem.inc ../driver/common/tx_isp_ae_start.h
clean() {	# a fresh session starts without the state of an ended one
	awk '/^static void t21_ae_session_start\(/{p=1} p{print} p&&/t21_ae_keep_start/{exit}' "$1" | grep -q '^	t21_ae_start_send = false;'
}
if [ "$1" != "--mutate" ]; then
	clean $D/tx_isp_t21_recovered.c || { echo "$N: FAIL (t21_ae_start_send of an ended session)"; exit 1; }
	timeout 60 $T/h || { echo "$N: FAIL"; exit 1; }
	timeout 60 $T/h old > $T/old && { echo "$N: FAIL (the stock law passes too: the test sees nothing)"; exit 1; }
	grep '^60 x' $T/old
	echo "$N: OK"; exit 0
fi
n=0
m() {	# m <file> <sed>
	cp $D/tx_isp_t21_adr_oem.inc $T/o.inc; cp ../driver/common/tx_isp_ae_start.h $T/s.h; cp $D/tx_isp_t21_recovered.c $T/r.c
	cp $T/$1 $T/before; sed "$2" $T/before > $T/$1
	cmp -s $T/before $T/$1 && { echo "$N: mutation does not apply: $2"; exit 1; }
	build $T/o.inc $T/s.h $T/r.c || { echo "$N: mutation did not build: $2"; exit 1; }
	timeout 60 $T/h > /dev/null && { echo "$N: mutation survived: $2"; exit 1; }
	n=$((n + 1))
}
m s.h 's/if (!s->armed)/if (1)/'
m s.h 's/\*num = target;/*num = mean;/'
m s.h 's/^		\*den \*= TX_ISP_AES_CLIP;/		;/'
m s.h 's/s->wait = wait;$/s->wait = 0;/'
m s.h 's/#define TX_ISP_AES_CUTS	6U/#define TX_ISP_AES_CUTS	1U/'
m s.h 's/if (s->cuts || !over || mean \/ 2 < target)/if (1)/'
m s.h 's/mean - mean \/ 3 <= target/1/'
m s.h 's/#define TX_ISP_AES_CLIP	2U/#define TX_ISP_AES_CLIP	400U/'
m o.inc 's/T21_AES_CLIP	190U/T21_AES_CLIP	30U/'
m o.inc 's/T21_AES_WAIT	3U/T21_AES_WAIT	1U/'
m o.inc 's/if (act == TX_ISP_AES_SCALE)/if (0)/'
m o.inc 's/if (t21_ae_start.probe) {/if (0) {/'
m o.inc 's/T21_AES_FIRST	2U/T21_AES_FIRST	4U/'
m o.inc 's/T21_AES_CLIP, T21_AES_WAIT) << sh;/T21_AES_CLIP, T21_AES_WAIT);/'
m s.h 's/if (s->brief \&\& /if (0 \&\& /'
# openimp #2627: a setting in the first runs, or in a converged AE
m s.h 's/^	s->open = s->armed .*//'
m s.h 's/if (s->quick \&\& !open) {/if (s->quick) {/'
m r.c 's/^	if (trig == 1) {.*/	if (0) {/'
m r.c 's/^	ACCESS_ONCE(force_trig) = 1;/	;/'
m r.c 's/^		((u32 \*)_ae_stat)\[1\] = 0;/		;/'
m o.inc 's/ev_new == ev_old \&\& trig_deflick == 0 \&\& T21_WORDS(trig_cal)\[0\] != 0 \&\& ctrls\[13\] == 0/ev_new == ev_old/'
m o.inc 's/^			if (force_trig != 1) {/			if (1) {/'
echo "$N: $n mutations killed"
