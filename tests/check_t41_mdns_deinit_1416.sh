#!/bin/sh
# check_t41_mdns_deinit_1416.sh [--mutate] [driver/t41]   (openimp #1416)
#
# Vendor tisp_mdns_deinit (tx-isp-t41.ko 0x5685c) clears info->runtime (+4)
# after vfree and before kfree(info), then clears the three tpm_cb MDNS hooks
# (+144/+148/+152) and returns 0.  Ours keeps one MDNS state (channel 0, like
# the vendor's one-word mdns_info) and refuses channel != 0 (documented in
# tools/ko_emu/specgen_args.tsv).
# Source guard: inside tisp_mdns_deinit the +4 clear follows private_vfree and
# precedes private_kfree, the three hook clears and 'return 0' are there.
# Oracle (needs T41_OEM_KO, T41_RECOVERED_O = tx_isp_t41_recovered.o of this
# tree, python3 unicorn + pyelftools, else SKIP): vendor == ours on channel 0
# with mdns_info NULL and pointing to a random state.
# --mutate: a dropped or misplaced +4 clear / hook clear must fail.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd)
d=${1:-$H/../driver/t41}
f=$d/tx_isp_t41_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t41]" >&2; exit 2; }
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
run() {  # $1 = source file
	awk '/^int32_t tisp_mdns_deinit\(int32_t vinum\)$/ {p=1; next}
		p && /^}/ {exit}
		p && /private_vfree\(/ {v=NR}
		p && /^ +\*\(uint32_t \*\)\(void \*\)\(info \+ 4\) = 0;$/ && v && !k {z=NR}
		p && /private_kfree\(info\);/ {k=NR}
		p && /callbacks\[144 \/ 4\] = 0;/ {c1=1}
		p && /callbacks\[148 \/ 4\] = 0;/ {c2=1}
		p && /callbacks\[152 \/ 4\] = 0;/ {c3=1}
		p && /^    return 0;$/ {r=1}
		END {exit !(v && z > v && k > z && c1 && c2 && c3 && r)}' "$1" ||
		{ echo "check_t41_mdns_deinit_1416: tisp_mdns_deinit is not vendor-equal (runtime clear / hooks / return)"; return 1; }
	return 0
}
run "$f" || exit 1
if [ $mut = 1 ]; then
	m=0; n=0
	mutant() {  # $1 = name, $2 = sed script
		n=$((n + 1)); sed "$2" "$f" > "$W/m.c"
		if run "$W/m.c" > /dev/null; then echo "check_t41_mdns_deinit_1416: mutant '$1' survived"; m=1; fi
	}
	L=$(grep -n '^int32_t tisp_mdns_deinit(int32_t vinum)$' "$f" | cut -d: -f1)
	mutant noclear "$L,/^}/{/(info + 4) = 0;/d;}"
	mutant offset "$L,/^}/s/(info + 4) = 0;/(info + 8) = 0;/"
	mutant hook "$L,/^}/{/callbacks\[148 \/ 4\] = 0;/d;}"
	mutant ret "$L,/^}/s/^    return 0;\$/    return -EINVAL;/"
	[ $m = 0 ] || exit 1
	echo "check_t41_mdns_deinit_1416: ok ($n/$n source mutants killed)"
fi
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_RECOVERED_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_mdns_deinit_1416: oracle SKIP (T41_OEM_KO / T41_RECOVERED_O / python3 unicorn+pyelftools missing)"
	exit 0
fi
for info in "w:0:0" "p:0:64"; do
	sed "s/@INFO@/$info/" "$H/t41_mdns_deinit_1416.spec" > "$W/spec"
	out=$(python3 "$H/../tools/ko_emu/t33_binoracle.py" "$T41_OEM_KO" "$T41_RECOVERED_O" "$W/spec" --n "${N:-1000}" 2>&1 | tail -1)
	echo "$out" | grep -q ' 0 mismatches$' || { echo "check_t41_mdns_deinit_1416: oracle FAIL ($info): $out"; exit 1; }
done
echo "check_t41_mdns_deinit_1416: oracle ok (vendor == ours, mdns_info NULL and live)"
