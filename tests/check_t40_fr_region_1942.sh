#!/bin/sh
# check_t40_fr_region_1942.sh [--mutate] [driver/t40]   (Lu-Fi/openimp #1942, beyond vendor: diagnostic)
# The T40 panic dump / flight recorder may only write into a window that lies inside the rmem= region
# of the running command line, and it is off by default.  Checks:
# 1. host test of t40_fr_region_ok() (bounds, alignment, wrap, KSEG1 limit, Eufy / other layouts);
# 2. source: panic_dump_phys default 0, set through the validating callback, every recorder write goes
#    through regtrace_fr_ptr() (validated base), no fixed kernel addresses, printk copy via kmsg_dump.
# --mutate: one-line mutations of the header and the source must each make a check fail.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t40}
t=$(cd "$(dirname "$0")" && pwd)
src=$d/tx_isp_t40_recovered.c; hdr=$d/tx_isp_t40_fr_region.h
[ -f "$src" ] && [ -f "$hdr" ] || { echo "usage: $0 [--mutate] [driver/t40]" >&2; exit 2; }
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
CC=${CC:-cc}

host() { # $1 header
	$CC -O1 -Wall -Werror -DFR_HDR="\"$1\"" -o "$tmp/h" "$t/t40_fr_region_1942_host.c" && "$tmp/h"
}

body() { awk -v h="$2" '$0 == h {p=1} p {print} p && /^}/ {exit}' "$1"; }

srccheck() { # $1 source
	s=$1; bad=0
	grep -q '^static uint regtrace_panic_dump_phys;' "$s" ||
		{ echo "check_t40_fr_region_1942: panic_dump_phys is not 0 by default"; bad=1; }
	grep -q '^module_param_cb(panic_dump_phys, &regtrace_panic_dump_phys_ops,' "$s" ||
		{ echo "check_t40_fr_region_1942: panic_dump_phys is not set through the validating callback"; bad=1; }
	sp=$(body "$s" 'static int regtrace_panic_dump_set_phys(const char *val, const struct kernel_param *kp)')
	echo "$sp" | grep -q 'if (ret || !t40_fr_region_ok(phys, base, size)) {' &&
		echo "$sp" | awk '/WRITE_ONCE\(regtrace_fr_base, 0U\);/ {z=1} /t40_fr_region_ok/ {c=1} /WRITE_ONCE\(regtrace_fr_base, phys\);/ {if (!z || !c) b=1; n++} END {exit b || n != 1}' ||
		{ echo "check_t40_fr_region_1942: set_phys does not clear, validate, then publish the base"; bad=1; }
	# the only uncached recorder address: regtrace_fr_ptr(); nothing else may use panic_dump_phys / a fixed tail
	n=$(grep -c 'KSEG1ADDR(regtrace_panic_dump_phys\|KSEG1ADDR(0xe9f\|KSEG1ADDR(base + off)' "$s")
	[ "$n" = 1 ] && grep -q '    return base ? (void \*)KSEG1ADDR(base + off) : NULL;' "$s" ||
		{ echo "check_t40_fr_region_1942: recorder writes bypass regtrace_fr_ptr ($n)"; bad=1; }
	fm=$(body "$s" 'static int regtrace_fr_mark(uint32_t id, uint32_t aux)')
	echo "$fm" | grep -q '^    if (!e)$' || { echo "check_t40_fr_region_1942: fr_mark writes without a window"; bad=1; }
	grep -q '0x8044229c\|0x80442298\|panic_dump_logbuf' "$s" &&
		{ echo "check_t40_fr_region_1942: fixed kernel addresses still in the source"; bad=1; }
	grep -q '^    if (kmsg_dump_register(&regtrace_panic_dumper))$' "$s" ||
		{ echo "check_t40_fr_region_1942: printk copy is not a kmsg_dumper"; bad=1; }
	return $bad
}

host "$hdr" >"$tmp/out" || { cat "$tmp/out"; exit 1; }
srccheck "$src" || exit 1
[ $mut = 1 ] || { echo "check_t40_fr_region_1942: OK"; exit 0; }

# header mutants (each must make the host test fail)
i=0; alive=0
for m in 's/ || (phys & T40_FR_PAGE_MASK)//' 's/phys < rmem_base || //' 's/ || end > rmem_end//' \
	's/end > T40_FR_KSEG1_LIMIT/0/' 's/(uint64_t)phys + T40_FR_REGION_SIZE/phys + T40_FR_REGION_SIZE/' \
	's/0x10000U /0x1000U /' 's/!phys || //' 's/end > rmem_end/end >= rmem_end + 1 + 0x1000/'; do
	i=$((i + 1)); sed "$m" "$hdr" >"$tmp/m.h"
	cmp -s "$hdr" "$tmp/m.h" && { echo "check_t40_fr_region_1942: header mutant $i did not apply: $m"; alive=1; continue; }
	host "$tmp/m.h" >/dev/null 2>&1 && { echo "check_t40_fr_region_1942: header mutant $i survived: $m"; alive=1; }
done
# source mutants (each must make the source check fail)
j=0
for m in 's/^static uint regtrace_panic_dump_phys;/static uint regtrace_panic_dump_phys = 0xe9f0000U;/' \
	's/^module_param_cb(panic_dump_phys, &regtrace_panic_dump_phys_ops,/module_param_named(panic_dump_phys, regtrace_panic_dump_phys, uint, 0644); \/\/ (/' \
	's/if (ret || !t40_fr_region_ok(phys, base, size)) {/if (ret) {/' \
	's/    WRITE_ONCE(regtrace_fr_base, 0U);//' \
	's/e = regtrace_fr_ptr(REGTRACE_FR2_EV_OFF);/e = (void *)KSEG1ADDR(regtrace_panic_dump_phys + REGTRACE_FR2_EV_OFF);/' \
	'/^static int regtrace_fr_mark(uint32_t id, uint32_t aux)$/,/^}/s/^    if (!e)$/    if (0)/' \
	's/^static int regtrace_panic_dump_registered;/static uint regtrace_panic_dump_logbuf_ptr = 0x8044229cU;\nstatic int regtrace_panic_dump_registered;/' \
	's/^    if (kmsg_dump_register(&regtrace_panic_dumper))$/    if (atomic_notifier_chain_register(\&panic_notifier_list, \&regtrace_panic_nb))/'; do
	j=$((j + 1)); sed "$m" "$src" >"$tmp/m.c"
	cmp -s "$src" "$tmp/m.c" && { echo "check_t40_fr_region_1942: source mutant $j did not apply: $m"; alive=1; continue; }
	srccheck "$tmp/m.c" >/dev/null 2>&1 && { echo "check_t40_fr_region_1942: source mutant $j survived: $m"; alive=1; }
done
[ $alive = 0 ] || exit 1
echo "check_t40_fr_region_1942: OK ($i header + $j source mutants killed)"
