#!/bin/sh
# check_t41_fr_region_1946.sh [--mutate]   (openimp #1946, diagnostic)
# The T41 flight recorder writes uncached into t41_fr_phys: only a 64 KiB window inside the rmem= region is taken.
# Host run of the real t41_fr_window_ok() + tx_isp_qbuf_phys_check(); source: the parameter is set through the checking
# callback, which clears the window first and publishes it last.
mut=0; [ "$1" = --mutate ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=$H/../driver/t41; n=check_t41_fr_region_1946
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
run() {	# $1 source
	awk '/^static inline int tx_isp_qbuf_phys_check\(/{p=1} p{print} p&&/^}/{exit}' "$H/../driver/include/tx_isp/tx_isp_guard.h" > "$W/guard.inc"
	awk '/^static bool t41_fr_window_ok\(/{p=1} p{print} p&&/^}/{exit}' "$1" > "$W/win.inc"
	${CC:-cc} -O1 -Wall -Werror -I"$W" -o "$W/h" "$H/t41_fr_region_1946_host.c" && timeout 10 "$W/h" || return 1
	awk '/^static int t41_fr_set_phys\(/{p=1} p{print} p&&/^}/{exit}' "$1" > "$W/set.c"
	awk '/WRITE_ONCE\(t41_fr_phys, 0U\);/{z=NR} /if \(!t41_fr_window_ok\(phys\)\)/{c=NR} /WRITE_ONCE\(t41_fr_phys, phys\);/{w=NR; k++}
		END{exit !(z && z<c && c<w && k==1)}' "$W/set.c" ||
		{ echo "$n: t41_fr_set_phys does not clear, check, then publish the window"; return 1; }
	grep -q '^module_param_cb(t41_fr_phys, &t41_fr_phys_ops, &t41_fr_phys, 0644);$' "$1" && grep -q '^static unsigned int t41_fr_phys;' "$1" &&
		! grep -q '^module_param(t41_fr_phys' "$1" || { echo "$n: t41_fr_phys is not set through the checking callback, default 0"; return 1; }
}
f=$D/tx_isp_t41_recovered.c
run "$f" || exit 1
echo "$n: ok"
[ $mut = 1 ] || exit 0
k=0
for m in 's/return !(phys \& 0xfffU) \&\& /return /' 's/phys <= 0x20000000U - 0x10000U \&\&$/1 \&\&/' 's/!tx_isp_qbuf_phys_check(phys, 0x10000U)/1/' \
	's/!tx_isp_qbuf_phys_check(phys, 0x10000U)/!tx_isp_qbuf_phys_check(phys, 0x1000U)/' \
	's/ \&\& READ_ONCE(tx_isp_rmem_window.state) == 1;/;/' 's/if (!t41_fr_window_ok(phys))/if (0)/' 's/^	WRITE_ONCE(t41_fr_phys, 0U);$//' \
	's/^module_param_cb(t41_fr_phys,.*/module_param(t41_fr_phys, uint, 0644);/'; do
	sed "$m" "$f" > "$W/m.c"
	cmp -s "$W/m.c" "$f" && { echo "$n: mutant did not apply: $m"; exit 1; }
	run "$W/m.c" >/dev/null 2>&1 && { echo "$n: mutant survived: $m"; exit 1; }
	k=$((k + 1))
done
echo "$n: $k mutants killed"
