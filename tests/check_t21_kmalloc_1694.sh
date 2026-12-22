#!/bin/sh
# check_t21_kmalloc_1694.sh [--mutate]   (openimp #1694, cross-SoC of #1676)
# T21 private_kmalloc prints the stock KERN_ERR "%s: kmalloc(%zu) failed" line when the allocation fails
# (stock tx-isp-t21.ko 0x3c0). Source guard + mutants; oracle tools/ko_emu/oracle_t21_kmalloc_1694.py
# (T21_OEM_KO + T21_RECOVERED_O, python3 unicorn/pyelftools; SKIP when missing).
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd)
f=${T21_DIR:-$H/../driver/t21}/tx_isp_t21_recovered.c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
src() {
	b=$(awk '$0 == "void *private_kmalloc(size_t size, gfp_t flags)" {p=1} p {print} p && /^}/ {exit}' "$1")
	echo "$b" | grep -qF 'if (!p)' &&
		echo "$b" | grep -qF 'printk(KERN_ERR "%s: kmalloc(%zu) failed\n", __func__, size);' ||
		{ echo "check_t21_kmalloc_1694: T21 private_kmalloc has no stock KERN_ERR line on failure"; return 1; }
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	n=0
	for m in '/printk(KERN_ERR "%s: kmalloc(%zu) failed/d' 's/if (!p)$/if (0)/' 's/kmalloc(%zu) failed/kmalloc failed/'; do
		sed "$m" "$f" > "$T/m.c"
		cmp -s "$f" "$T/m.c" && { echo "check_t21_kmalloc_1694: mutant did not apply: $m"; exit 1; }
		src "$T/m.c" >/dev/null && { echo "check_t21_kmalloc_1694: mutant survived: $m"; exit 1; }
		n=$((n + 1))
	done
	echo "check_t21_kmalloc_1694: $n/$n source mutants killed"
fi
python3 -c "import unicorn, elftools" 2>/dev/null || { echo "check_t21_kmalloc_1694: source ok, oracle SKIP (python3 unicorn+pyelftools)"; exit 0; }
[ -r "${T21_OEM_KO:-}" ] && [ -r "${T21_RECOVERED_O:-}" ] || { echo "check_t21_kmalloc_1694: oracle SKIP (T21_OEM_KO / T21_RECOVERED_O)"; exit 0; }
out=$(python3 "$H/../tools/ko_emu/oracle_t21_kmalloc_1694.py" "$T21_OEM_KO" "$T21_RECOVERED_O" --n "${N:-400}" 2>&1 | tail -1)
echo "$out" | grep -q ' 0 mismatches$' || { echo "check_t21_kmalloc_1694: oracle FAIL: $out"; exit 1; }
echo "check_t21_kmalloc_1694: ok (oracle vendor == ours)"
