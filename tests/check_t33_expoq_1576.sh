#!/bin/sh
# check_t33_expoq_1576.sh [driver] [--mutate]   (Lu-Fi/openimp#1576)
# The T33 sensor exposure goes out at the vendor's event (tx-isp-t33.ko: AE allocation in the interrupt
# 0xfea94 before fd_work0 is queued 0xff1a4): host replay of tx_isp_t33_expoq.h (t33_expoq_1576_host.c),
# plus the wiring in tx_isp_t33_aec.c / tx_isp_t32_hw.c.  --mutate: every mutant must turn the check red.
d=${1:-$(dirname "$0")/../driver}
t=$(cd "$(dirname "$0")" && pwd)
h=$d/t32/tx_isp_t33_expoq.h; ae=$d/t33/tx_isp_t33_aec.c; hw=$d/t32/tx_isp_t32_hw.c
for f in "$h" "$ae" "$hw"; do [ -f "$f" ] || { echo "usage: $0 [driver] [--mutate]" >&2; exit 2; }; done
CC=${CC:-cc}
tmp=$(mktemp -d) || exit 2
trap 'rm -rf "$tmp"' EXIT

body() { awk -v s="$2" 'index($0, s) == 1 {on = 1} on {print} on && /^}/ {exit}' "$1"; }

# $1: dir with tx_isp_t33_expoq.h, $2: tx_isp_t33_aec.c, $3: tx_isp_t32_hw.c
run() {
	$CC -O1 -Wall -Wextra -Werror -I"$1" "$t/t33_expoq_1576_host.c" -o "$tmp/x" 2>"$tmp/cc.log" || { echo "build failed"; return 1; }
	"$tmp/x" >"$tmp/run.log" || { grep FAIL "$tmp/run.log" | head -3; return 1; }
	w=$(body "$2" 'static void aec_work_fn(')
	q=$(echo "$w" | grep -n 'aec_expo_queue(packed, first);' | head -1 | cut -d: -f1)
	c=$(echo "$w" | grep -n 't33_ae_calc_process(' | head -1 | cut -d: -f1)
	a=$(echo "$w" | grep -n 't33_ae_int_hist(' | head -1 | cut -d: -f1)
	if [ -z "$q" ] || [ -z "$c" ] || [ -z "$a" ] || [ "$q" -ge "$c" ] || [ "$q" -le "$a" ]; then
		echo "the AE work must queue the sensor word after the allocation and before the calc"
		return 1
	fi
	echo "$w" | grep -q 'first = aec_xq_first;' || { echo "the AE work does not take the AE interrupt's first event"; return 1; }
	x=$(body "$2" 'static void aec_expo_queue(')
	echo "$x" | grep -q 'schedule_work(&aec_expo_work);' || { echo "the queue does not send at once after a missed event"; return 1; }
	x=$(body "$2" 'void t33_aec_irq4(')
	echo "$x" | grep -q 't33_expoq_first(&aec_xq, fd && t32_core_sensor_expo_fs() == 0)' || { echo "irq 4 does not mark its first event"; return 1; }
	grep -q 't33_aec_irq4(isp_rd(T33_AE_IDX_REG), sta & 1);' "$3" || { echo "the ISR does not pass the frame done of the same interrupt"; return 1; }
	for f in t33_aec_frame_done t33_aec_frame_start; do
		body "$2" "void $f(" | grep -q 'aec_expo_event()' || { echo "$f does not count its event"; return 1; }
	done
	return 0
}

if [ "$2" != "--mutate" ]; then
	if r=$(run "$(dirname "$h")" "$ae" "$hw"); then echo "check_t33_expoq_1576: ok"; exit 0; fi
	echo "check_t33_expoq_1576: $r"; exit 1
fi

fail=0
n=0
mut() {	# $1 name, $2 file (h|ae|hw), $3 sed expression
	n=$((n + 1))
	mkdir -p "$tmp/m"
	cp "$h" "$tmp/m/tx_isp_t33_expoq.h"; cp "$ae" "$tmp/m/aec.c"; cp "$hw" "$tmp/m/hw.c"
	case $2 in h) f=$tmp/m/tx_isp_t33_expoq.h ;; ae) f=$tmp/m/aec.c ;; hw) f=$tmp/m/hw.c ;; esac
	sed -i "$3" "$f"
	if cmp -s "$f" "$(case $2 in h) echo "$h" ;; ae) echo "$ae" ;; hw) echo "$hw" ;; esac)"; then
		echo "mutant $n ($1): sed did not apply"; fail=1; return
	fi
	if run "$tmp/m" "$tmp/m/aec.c" "$tmp/m/hw.c" >/dev/null; then echo "mutant $n ($1): SURVIVED"; fail=1
	else echo "mutant $n ($1): killed"; fi
}
mut "no kick (old #1333 timing)" h 's/^\tq->empty_ok = false;$/\treturn false;/'
mut "same isr ignored" h 's/return same_isr ? q->seq : q->seq + 1;/return q->seq + 1;/'
mut "always the current event" h 's/return same_isr ? q->seq : q->seq + 1;/return q->seq;/'
mut "late not counted" h 's/q->late++;/;/'
mut "empty mark not set" h 's/^\tq->empty_ok = true;$/\tq->empty_ok = false;/'
mut "queue after the calc" ae '/aec_expo_queue(packed, first);/d'
mut "isr drops the frame done" hw 's/t33_aec_irq4(isp_rd(T33_AE_IDX_REG), sta \& 1);/t33_aec_irq4(isp_rd(T33_AE_IDX_REG), 0);/'
[ $fail -eq 0 ] && echo "check_t33_expoq_1576 --mutate: $n mutants killed"
exit $fail
