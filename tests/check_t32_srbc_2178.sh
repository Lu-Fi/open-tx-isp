#!/bin/sh
# T32/T33 ISP soft reset sequence (openimp #2178): the driver bodies (t32_srbc_wait, t32_srbc_reset_pulse,
# t32_isp_soft_reset) of both builds against the vendor private_reset_tx_isp_module transcribed in
# t32_srbc_2178_host.c (T33 ko 0x16468-0x1658c, T32 ko 0x177cc-0x1783c): identical SRBC write / wait traces.
# Every mutant must fail (a mutant that does not build counts as an error).  Usage: check_t32_srbc_2178.sh [driver dir]
D=${1:-$(dirname "$0")/../driver}
CC=${CC:-cc}
HOST=$(dirname "$0")/t32_srbc_2178_host.c
T=$(mktemp -d /tmp/t32srbc.XXXXXX) || exit 1
trap 'rm -rf "$T"' EXIT
body() { awk -v s="$2" 'index($0, s) == 1 && !/;$/ {on = 1} on {print} on && /^}/ {exit}' "$1"; }
run() { # <core.c> <t32|t33> <tag>; rc 2 = does not build
	def=
	[ "$2" = t33 ] && def=-DTX_ISP_T33
	{ grep 'DEFINE_SPINLOCK(t32_srbc_lock);' "$1"; body "$1" 'void t32_srbc_change('; body "$1" 'static void t32_srbc_wait('; body "$1" 'static void t32_srbc_reset_pulse('; body "$1" 'static void t32_isp_soft_reset('; } >"$T/$3.b"
	[ "$(grep -c '^}' "$T/$3.b")" = 4 ] || return 2
	awk -v bf="$T/$3.b" '$0 == "SRBC_BODIES" {while ((getline l < bf) > 0) print l; next} {print}' "$HOST" >"$T/$3.c"
	$CC -O1 -w $def "$T/$3.c" -o "$T/$3" 2>"$T/$3.err" || return 2
	"$T/$3" >"$T/$3.log" 2>&1 || return 1
}
c=$D/t32/tx_isp_t32_core.c
[ -f "$c" ] || { echo "usage: $0 [driver dir]" >&2; exit 2; }
rc=0
for b in t32 t33; do
	run "$c" $b ok-$b || { echo "t32_srbc_2178: $b FAIL"; head -4 "$T/ok-$b.log" "$T/ok-$b.err" 2>/dev/null; rc=1; }
done
[ $rc = 0 ] || exit 1
n=0
mut() { # <name> <t32|t33> <sed>
	n=$((n + 1))
	sed "$3" "$c" >"$T/m$n.c"
	cmp -s "$c" "$T/m$n.c" && { echo "t32_srbc_2178: mutant $1 did not apply"; exit 1; }
	run "$T/m$n.c" "$2" m$n
	r=$?
	[ $r = 2 ] && { echo "t32_srbc_2178: mutant $1 does not build"; exit 1; }
	[ $r = 0 ] && { echo "t32_srbc_2178: mutant $1 survived"; exit 1; }
	echo "t32_srbc_2178: mutant $1 killed"
}
P='/^static void t32_srbc_reset_pulse(/,/^}/'
mut t33-t32-pulse t33 "$P"'{/^#ifdef TX_ISP_T33/s/.*/#if 0/}'
mut t33-no-wait1 t33 "$P"'{0,/t32_srbc_wait();/s/	t32_srbc_wait();/	(void)0;/}'
mut t33-stop-first t33 "$P"'{s/t32_srbc_change(0, 1u << 22);/t32_srbc_change(1u << 21, 1u << 22);/}'
mut t33-keep-stop t33 "$P"'{/t32_srbc_change(1u << 21, 0);/d}'
mut t32-held t32 "$P"'{/^#ifdef TX_ISP_T33/s/.*/#if 1/}'
mut t32-no-clear t32 "$P"'{/^#else/,/^#endif/{/t32_srbc_change(1u << 22, 0);/d}}'
mut wait-zeratul t33 '/^static void t32_srbc_wait(/,/^}/s/if (zeratul_open)/if (!zeratul_open)/'
mut wait-ms t32 '/^static void t32_srbc_wait(/,/^}/s/msleep(2);/msleep(1);/'
mut wait-us t33 '/^static void t32_srbc_wait(/,/^}/s/udelay(1000);/udelay(100);/'
mut poll-wait t32 '/^static void t32_isp_soft_reset(/,/^}/{0,/t32_srbc_wait();/s/t32_srbc_wait();/msleep(2);/}'
mut polls-499 t33 '/^static void t32_isp_soft_reset(/,/^}/{0,/tries = 500/s/tries = 500/tries = 499/}'
mut ack-bit t32 '/^static void t32_isp_soft_reset(/,/^}/{0,/(1u << 20)/s/(1u << 20)/(1u << 19)/}'
# openimp #2635: read and write of one change with the interrupts off, also for the IVDC reset (bit 19)
C='/^void t32_srbc_change(/,/^}/'
mut srbc-unlocked t32 "$C"'{/spin_lock_irqsave/d;/spin_unlock_irqrestore/d}'
mut srbc-early-read t33 "$C"'{/spin_lock_irqsave/d;s/^\twritel((readl(srbc)/\tu32 v = readl(srbc); spin_lock_irqsave(\&t32_srbc_lock, flags); writel((v/}'
grep -q 'srbc_change = t32_srbc_change,' "$D/t32/tx_isp_t32_ivdcdrv.c" || { echo "t32_srbc_2178: IVDC reset not through t32_srbc_change"; exit 1; }
[ "$(cat "$D"/t32/tx_isp_t32_core.c "$D"/t32/tx_isp_t32_ivdc*.[ch] | grep -c 'writel(.*srbc)\|cpm + ')" = 1 ] || { echo "t32_srbc_2178: SRBC written outside t32_srbc_change"; exit 1; }
echo "t32_srbc_2178: PASS ($n mutants killed)"
