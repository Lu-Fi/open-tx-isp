#!/bin/sh
# check_t41_dead_tails_539h.sh [--mutate]   (openimp #539, de-lift round fableH 2026-12-22)
# Dead machine-lifted T41 code removed: the unreachable lifted tails behind the hand-written bodies of
# tisp_s_mdns_ratio and ivdc_misc_unlocked_ioctl.
# This guard keeps them out: no lifted label / goto in the two functions.  --mutate: a revived tail must fail.
# No temporary files: mutants are piped.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); f=${T41_DIR:-$H/../driver/t41}/tx_isp_t41_recovered.c
[ -r "$f" ] || { echo "check_t41_dead_tails_539h: $f not readable"; exit 1; }
src() {
	t=$(cat); r=0
	for fn in 'int32_t tisp_s_mdns_ratio(uint32_t a0)' 'original=ivdc_misc_unlocked_ioctl */'; do
		body=$(printf '%s\n' "$t" | awk -v h="$fn" 'index($0, h) && !/;$/ {p=1} p{print} p&&/^}/{p=0}')
		[ -n "$body" ] || { echo "check_t41_dead_tails_539h: $fn not found"; r=1; continue; }
		n=$(printf '%s\n' "$body" | grep -cE 'goto |^[A-Za-z_0-9]+0x[0-9a-f]+:|\(uintptr_t \(\*\)\(')
		[ "$n" = 0 ] || { echo "check_t41_dead_tails_539h: lifted tail is back in: $fn ($n lines)"; r=1; }
	done
	return $r
}
src < "$f" || exit 1
echo "check_t41_dead_tails_539h: source ok"
[ $mut = 1 ] || exit 0
k=0
while read -r m; do
	[ "$(sed "$m" "$f" | cksum)" != "$(cksum < "$f")" ] || { echo "check_t41_dead_tails_539h: mutation does not apply: $m"; exit 1; }
	if sed "$m" "$f" | src > /dev/null; then echo "check_t41_dead_tails_539h: mutation survived: $m"; exit 1; fi
	k=$((k + 1))
done <<'MUT'
/^int32_t tisp_s_mdns_ratio(uint32_t a0)$/,/^}/s/^    return tisp_mdns_refresh(.*$/&\ntisp_s_mdns_ratio0x50:\n    return 0;/
/^long ivdc_misc_unlocked_ioctl(struct file \*filp, unsigned int cmd,$/,/^}/s/^        return -1;$/        goto out;/
MUT
echo "check_t41_dead_tails_539h: $k/$k source mutations killed"
