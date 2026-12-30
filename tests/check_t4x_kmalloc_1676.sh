#!/bin/sh
# check_t4x_kmalloc_1676.sh [--mutate]   (openimp #1676, #1688)
# private_kmalloc like stock: T41 (tx-isp-t41.ko 0xc24) and T40 (tx-isp-t40.ko 0x784) call __kmalloc with the
# caller's flags and print KERN_ERR "%s: kmalloc(%zu) failed" when it returns NULL.
# Source guard + source mutants; oracle tools/ko_emu/oracle_t4x_kmalloc_1676.py (T41_OEM_KO + T41_RECOVERED_O,
# T40_OEM_KO + T40_RECOVERED_O, python3 unicorn/pyelftools; each pair SKIPs when missing).
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd)
f41=${T41_DIR:-$H/../driver/t41}/tx_isp_t41_recovered.c; f40=${T40_DIR:-$H/../driver/t40}/tx_isp_t40_recovered.c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
src() {
	b=$(awk '$0 == "void *private_kmalloc(size_t size, gfp_t flags)" {p=1} p {print} p && /^}/ {exit}' "$1")
	echo "$b" | grep -qF 'void *p = __kmalloc(size, flags);' &&
		echo "$b" | grep -qF 'printk(KERN_ERR "%s: kmalloc(%zu) failed\n", __func__, size);' ||
		{ echo "check_t4x_kmalloc_1676: $2 private_kmalloc is not stock (caller's flags + KERN_ERR line)"; return 1; }
}
src "$f41" T41 || exit 1
src "$f40" T40 || exit 1
if [ $mut = 1 ]; then
	n=0
	for x in "$f41:T41" "$f40:T40"; do
		f=${x%:*}
		for m in 's/void \*p = __kmalloc(size, flags);/void *p = __kmalloc(size, GFP_KERNEL);/' \
			'/printk(KERN_ERR "%s: kmalloc(%zu) failed/d'; do
			sed "$m" "$f" > "$T/m.c"
			cmp -s "$f" "$T/m.c" && { echo "check_t4x_kmalloc_1676: ${x#*:} mutant did not apply: $m"; exit 1; }
			src "$T/m.c" "${x#*:}" >/dev/null && { echo "check_t4x_kmalloc_1676: ${x#*:} mutant survived: $m"; exit 1; }
			n=$((n + 1))
		done
	done
	echo "check_t4x_kmalloc_1676: $n/$n source mutants killed"
fi
python3 -c "import unicorn, elftools" 2>/dev/null || { echo "check_t4x_kmalloc_1676: source ok, oracle SKIP (python3 unicorn+pyelftools)"; [ -z "${T40_ORACLE_STRICT:-}" ] || exit 1; exit 0; }
K=$H/../tools/ko_emu; done_=
for s in 41 40; do
	eval ko=\${T${s}_OEM_KO:-} o=\${T${s}_RECOVERED_O:-}
	[ -r "$ko" ] && [ -r "$o" ] || { echo "check_t4x_kmalloc_1676: T$s oracle SKIP (T${s}_OEM_KO / T${s}_RECOVERED_O)"; [ -z "${T40_ORACLE_STRICT:-}" ] || exit 1; continue; }
	out=$(python3 "$K/oracle_t4x_kmalloc_1676.py" "$ko" "$o" --n "${N:-400}" 2>&1 | tail -1)
	echo "$out" | grep -q ' 0 mismatches$' || { echo "check_t4x_kmalloc_1676: oracle FAIL T$s: $out"; exit 1; }
	done_="$done_ T$s"
done
echo "check_t4x_kmalloc_1676: ok (oracle vendor == ours:${done_:- none})"
