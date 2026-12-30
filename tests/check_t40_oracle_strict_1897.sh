#!/bin/sh
# openimp #1897: with T40_ORACLE_STRICT=1 (set by the merge gate and `make check-oracles`) a T40 vendor comparison that
# cannot run is a failure.  Every script that names T40_OEM_KO and can skip must honour it; the ones that skip for
# missing inputs are run without them: 0 = plain, not 0 = strict.  --mutate: a script without the rule is found.
cd "$(dirname "$0")" || exit 2
N=check_t40_oracle_strict_1897
lacks() {	# print the files that skip without the rule
	for f in "$@"; do
		grep -q 'T40_OEM_KO' "$f" && grep -q 'echo.*SKIP' "$f" && ! grep -q 'T40_ORACLE_STRICT' "$f" && echo "$f"
	done
	return 0
}
b=$(lacks ./*.sh | grep -v -e /oracle_local_defaults.sh -e "/$N.sh")
[ -z "$b" ] || { echo "$N: FAIL, skips although T40_ORACLE_STRICT=1:" $b; exit 1; }
for t in check_t40_lsc_mirror_flip_1408 check_t40_ratio_contrast_1409 check_t40_mod_einval_1682 check_t4x_kmalloc_1676 \
	t4x_delift_539d_oracle check_t40_vic_start_1699 check_t40_vic_isr_539; do
	r() { env -u T40_OEM_KO -u T41_OEM_KO -u T40_RECOVERED_O -u T40_RECOVERED_NOINL_O -u T41_RECOVERED_O T40_ORACLE_STRICT="$1" sh ./$t.sh > /dev/null 2>&1; }
	r "" || { echo "$N: FAIL: $t without inputs, not strict: rc not 0"; exit 1; }
	r 1 && { echo "$N: FAIL: $t skips in strict mode"; exit 1; }
done
if [ "$1" = "--mutate" ]; then
	T=$(mktemp -d) || exit 2; trap 'rm -rf $T' EXIT
	sed '/T40_ORACLE_STRICT/d' check_t40_mod_einval_1682.sh > "$T/m.sh"
	[ "$(lacks "$T/m.sh")" = "$T/m.sh" ] || { echo "$N: mutant not found"; exit 1; }
fi
echo "$N: OK"
