#!/bin/sh
# openimp #2593 (beyond vendor): T23 session with the kept exposure of a dark scene in a much brighter one.  Closed loop of
# the real ae0_tune2 + driver/common/tx_isp_ae_start.h; the stock law alone must fail the same limits.  --mutate: mutants die.
set -e
cd "$(dirname "$0")"
N=t23_ae_lightstep_2593
T=$(mktemp -d); trap 'rm -rf $T' EXIT
D=../driver/t23
build() {	# build <ae_oem.inc> <ae_start.h>
	mkdir -p $T/b/x $T/b/common
	cp "$2" $T/b/common/tx_isp_ae_start.h
	python3 - "$1" $T/b/x/t23_ae0_tune2.inc <<'PY'
import sys
s = open(sys.argv[1]).read()
d = s.index('/* o32 calls of the 64-bit fixed-point helpers: q in a0, x in a2:a3, y (and z) on the stack (openimp #539) */')
e = s.index('static noinline uint64_t LA_ae0_tune2(uint32_t r_a0, uint32_t r_a1, uint32_t r_a2, uint32_t r_a3, uint32_t csp)\n{', d)
open(sys.argv[2], 'w').write(s[d:s.index('\n}\n', e) + 3])
PY
	gcc -O1 -w -no-pie -I$T/b/x -I. -o $T/h t23_ae_lightstep_2593.c -lz
}
build $D/tx_isp_t23_ae_oem.inc ../driver/common/tx_isp_ae_start.h
clean() {	# a fresh session starts without the state of an ended one
	awk '/^static void t23_aelift_start\(void\)$/{p=1} p{print} p&&/t23_aelift_session_keep/{exit}' "$1" | grep -A1 '^	if (fresh)$' | grep -q '^		t23_ae_start.armed = 0;'
}
if [ "$1" != "--mutate" ]; then
	clean $D/tx_isp_t23_ae_oem_glue.inc || { echo "$N: FAIL (start state of an ended session)"; exit 1; }
	timeout 60 $T/h || { echo "$N: FAIL"; exit 1; }
	timeout 60 $T/h old > $T/old && { echo "$N: FAIL (the stock law passes too: the test sees nothing)"; exit 1; }
	grep '^380' $T/old
	grep -q 'msleep(t23_aelift_frame_ms());' $D/tx_isp_t23_core.c || { echo "$N: FAIL (first picture with the mode table)"; exit 1; }
	echo "$N: OK"; exit 0
fi
n=0
m() {	# m <file> <sed>
	cp $D/tx_isp_t23_ae_oem.inc $T/o.inc; cp ../driver/common/tx_isp_ae_start.h $T/s.h
	cp $T/$1 $T/before; sed "$2" $T/before > $T/$1
	cmp -s $T/before $T/$1 && { echo "$N: mutation does not apply: $2"; exit 1; }
	build $T/o.inc $T/s.h || { echo "$N: mutation did not build: $2"; exit 1; }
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
m o.inc 's/T23_AES_CLIP	640U/T23_AES_CLIP	100U/'
m o.inc 's/T23_AES_WAIT	3U/T23_AES_WAIT	1U/'
m o.inc 's/if (act == TX_ISP_AES_SCALE)/if (0)/'
m o.inc 's/if (t23_ae_start.probe) {/if (0) {/'
m o.inc 's/T23_AES_CLIP, T23_AES_WAIT) << (q & 31);/T23_AES_CLIP, T23_AES_WAIT);/'
m s.h 's/if (s->brief \&\& /if (0 \&\& /'
m s.h 's/^	s->open = s->armed .*//'
m s.h 's/^		s->black = 1;$//'
m s.h 's/if (mean == 1 \&\& !TX_ISP_AES_CLIMB) {/if (0) {/'
m s.h 's/if (s->quick \&\& !open) {/if (s->quick) {/'
# openimp #2627: a setting in the first runs
m o.inc 's/ev_new == ev_old \&\& flag\[6\] == 0 \&\& flag\[7\] != 0/ev_new == ev_old/'
m o.inc 's/^		if (flag\[5\] != 1) {/		if (1) {/'
echo "$N: $n mutations killed"
