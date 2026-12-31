#!/bin/sh
# check_cpm_change_2661.sh [driver dir]   (openimp #2661)
# T21 / T30 / T31: the ISP reset changes the CPM reset register with the interrupts off, one read and write at a time, so a
# change of the USB PHY or VPU driver in between is kept.  The driver functions run against cpm_change_2661_host.c.
h=$(cd "$(dirname "$0")" && pwd); D=${1:-$h/../driver}; N=check_cpm_change_2661
T=$(mktemp -d) || exit 2
trap 'rm -rf "$T"' EXIT
H=$D/common/tx_isp_cpm_change.h
run() { # header, source; rc 2 = does not build
	awk '/^static inline void tx_isp_cpm_change\(/ { p = 1 } p { print } p && /^}/ { exit }' "$1" > "$T/cpm.inc"
	awk '/^(int|int32_t) private_reset_tx_isp_module\([^;]*$/ { p = 1 } p { print } p && /^}/ { exit }' "$2" > "$T/fn.inc"
	[ -s "$T/cpm.inc" ] && [ -s "$T/fn.inc" ] || return 2
	${HOSTCC:-cc} -std=gnu11 -O1 -w -fno-pie -no-pie -I"$T" -o "$T/host" "$h/cpm_change_2661_host.c" 2> "$T/err" || return 2
	timeout 20 "$T/host"
}
n=0
for f in t21/tx_isp_t21_recovered.c t30/tx_isp_t30_recovered.c t31/tx_isp_module.c; do
	run "$H" "$D/$f" || { echo "$N: $f FAIL"; head -5 "$T/err"; exit 1; }
	while IFS='|' read -r w m; do
		cp "$H" "$T/h"; cp "$D/$f" "$T/c"
		sed -i "$m" "$T/$w"
		cmp -s "$H" "$T/h" && cmp -s "$D/$f" "$T/c" && { echo "$N: $f: mutant does not apply: $m"; exit 1; }
		run "$T/h" "$T/c" > /dev/null 2>&1
		[ $? = 1 ] || { echo "$N: $f: mutant survived or does not build: $m"; exit 1; }
		n=$((n + 1))
	done <<'M'
h|/local_irq_save/d;/local_irq_restore/d
h|/local_irq_save/d;s/^\t\*reg = .*/\tu32 v = *reg; local_irq_save(flags); *reg = (v \& ~clear) | set;/
h|/local_irq_restore/d;s/^\t\*reg = .*/\tu32 v = (*reg \& ~clear) | set; local_irq_restore(flags); *reg = v;/
h|s/& ~clear//
c|/^\(int\|int32_t\) private_reset_tx_isp_module(/,/^}/s/tx_isp_cpm_change(\([a-z_]*\), 0, /tx_isp_cpm_change(\1, 0, 0x800000 | /
c|/^\(int\|int32_t\) private_reset_tx_isp_module(/,/^}/{0,/private_msleep(2)/s/private_msleep(2)/private_msleep(1)/}
c|/^\(int\|int32_t\) private_reset_tx_isp_module(/,/^}/s/timeout = 500/timeout = 499/
M
done
# no plain change left
grep -nE '^[^/]*\*(reset_reg|cpm_srbc|reg) (\|= 0x200000|&= ~|= (reset_reg|val|value)[ ;])' "$D/t21/tx_isp_t21_recovered.c" "$D/t30/tx_isp_t30_recovered.c" \
	"$D/t31/tx_isp_module.c" && { echo "$N: plain write"; exit 1; }
echo "$N: ok ($n mutants killed)"
