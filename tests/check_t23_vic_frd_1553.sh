#!/bin/sh
# check_t23_vic_frd_1553.sh [driver/t23]   (Lu-Fi/openimp#1553)
# isp-w02 = stock isp_vic_frd_show (tx-isp-t23.ko 0x1074): " %d, %d" = vic+0x164 frame count and the sum of the
# 13 vic_err words (stored to vic+0x168), then the 13 words. vic_err is the 52-byte .bss object at 0x80; the stock VIC ISR
# (0x30f0..) bumps these offsets in this source order (a shared +48 for most horizontal/vertical/mipi channels).
d=${1:-$(dirname "$0")/../driver/t23}; c=$d/tx_isp_t23_core.c
[ -f "$c" ] || { echo "usage: $0 [driver/t23]" >&2; exit 2; }
fail=0
sh=$(awk '/^static int regtrace_t23_vic_proc_show\(.*[^;]$/{on=1} on{print} on&&/^}/{exit}' "$c")
chk() { echo "$sh" | grep -qF -- "$1" || { echo "check_t23_vic_frd_1553: show lacks: $1"; fail=1; }; }
chk 'seq_printf(seq, " %d, %d\n", *(uint32_t *)(vic + 356), sum);'
chk '"%d, %d, %d, %d, %d, %d, %d, %d, %d, %d, %d, %d, %d\n"'
chk '*(uint32_t *)(vic + 360) = sum;'
chk 'for (i = 0; i < 13; i++)'
chk 'sum += vic_err_words[i];'
for k in 0 1 2 3 4 5 6 7 8 9 10 11 12; do chk "vic_err_words[$k]"; done
grep -qF 'static uint32_t vic_err_words[13];' "$c" || { echo "check_t23_vic_frd_1553: vic_err is not 13 words"; fail=1; }
isr=$(awk '/^[a-z0-9_]* isp_vic_interrupt_service_routine\(.*[^;]$/{on=1} on{print} on&&/^}/{exit}' "$c")
got=$(echo "$isr" | sed -n 's/^ *\(vic_err\|data_a8f[0-9a-f]*\) += 1;.*/\1/p' | while read n; do
	case $n in vic_err) echo 0;; data_a8f*) echo $(( (0x${n#data_a8f} - 0x40) ));; esac; done | tr '\n' ' ')
want="44 0 48 48 48 4 48 48 48 8 12 16 20 24 28 32 48 48 48 36 48 48 48 40 "
[ "$got" = "$want" ] || { echo "check_t23_vic_frd_1553: ISR counter offsets '$got' != stock '$want'"; fail=1; }
[ $fail -eq 0 ] && echo "check_t23_vic_frd_1553: ok"
exit $fail
