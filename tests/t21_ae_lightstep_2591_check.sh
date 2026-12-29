#!/bin/sh
# openimp #2591 (beyond vendor): T21 session with the kept exposure of a dark scene in a much brighter one.  Closed loop of
# the real ae_tune2 + driver/common/tx_isp_ae_start.h; the stock law alone must fail the same limits.  --mutate: mutants die.
set -e
cd "$(dirname "$0")"
N=t21_ae_lightstep_2591
T=$(mktemp -d); trap 'rm -rf $T' EXIT
D=../driver/t21
build() {	# build <ae_oem.inc> <ae_start.h>
	mkdir -p $T/b/x $T/b/common
	cp "$2" $T/b/common/tx_isp_ae_start.h
	python3 - "$1" $T/b/x/t21_ae_tune2.inc <<'PY'
import sys
s = open(sys.argv[1]).read()
d = s.index('/* o32 calls of the 64-bit fixed-point helpers')
e = s.index('static uint64_t L_ae_tune2(uint32_t exp_va, uint32_t ev_list_va, uint32_t unused, uint32_t at_list_va, uint32_t stack_va)\n{', d)
open(sys.argv[2], 'w').write(s[d:s.index('\n}\n', e) + 3])
PY
	gcc -O1 -w -no-pie -I$T/b/x -I. -o $T/h t21_ae_lightstep_2591.c -lz
}
build $D/tx_isp_t21_adr_oem.inc ../driver/common/tx_isp_ae_start.h
if [ "$1" != "--mutate" ]; then
	timeout 60 $T/h || { echo "$N: FAIL"; exit 1; }
	timeout 60 $T/h old > $T/old && { echo "$N: FAIL (the stock law passes too: the test sees nothing)"; exit 1; }
	grep '^60 x' $T/old
	echo "$N: OK"; exit 0
fi
n=0
m() {	# m <file> <sed>
	cp $D/tx_isp_t21_adr_oem.inc $T/o.inc; cp ../driver/common/tx_isp_ae_start.h $T/s.h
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
m o.inc 's/T21_AES_CLIP	190U/T21_AES_CLIP	30U/'
m o.inc 's/T21_AES_WAIT	3U/T21_AES_WAIT	1U/'
m o.inc 's/if (act == TX_ISP_AES_SCALE)/if (0)/'
m o.inc 's/if (t21_ae_start.probe) {/if (0) {/'
m o.inc 's/T21_AES_FIRST	2U/T21_AES_FIRST	4U/'
m o.inc 's/T21_AES_CLIP, T21_AES_WAIT) << sh;/T21_AES_CLIP, T21_AES_WAIT);/'
m s.h 's/if (s->brief \&\& /if (0 \&\& /'
echo "$N: $n mutations killed"
