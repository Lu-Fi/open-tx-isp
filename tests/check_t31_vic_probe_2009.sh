#!/bin/sh
# check_t31_vic_probe_2009.sh [--mutate] [driver/t31]   (Lu-Fi/openimp#2009)
# The VIC object is created by tx_isp_create_vic_device(), published in ourISPdev->vic_dev and unmapped + freed by
# tx_isp_exit().  tx_isp_vic_probe() must not free it on a tx_isp_subdev_init() error: ourISPdev->vic_dev kept the
# pointer (use after free in ISRs / ioctls, double free and iounmap of freed memory at exit).
# Source rules: no kfree(vic_dev) in tx_isp_vic_probe; tx_isp_exit frees ourISPdev->vic_dev and clears the pointer;
# tx_isp_create_vic_device frees only before it publishes.
# --mutate: mutants must fail.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t31}
n=check_t31_vic_probe_2009
v=$d/tx_isp_vic.c; m=$d/tx_isp_module.c
[ -f "$v" ] && [ -f "$m" ] || { echo "usage: $0 [--mutate] [driver/t31]" >&2; exit 2; }
if [ $mut = 1 ]; then
	k=0
	while IFS='|' read -r file expr; do
		[ -n "$file" ] || continue
		w=$(mktemp -d); cp "$v" "$m" "$w/"
		sed -i "$expr" "$w/$file"
		cmp -s "$d/$file" "$w/$file" && { echo "$n: mutation did not apply: $file $expr"; rm -rf "$w"; exit 1; }
		if sh "$0" "$w" >/dev/null 2>&1; then echo "$n: mutant not caught: $file $expr"; rm -rf "$w"; exit 1; fi
		rm -rf "$w"; k=$((k + 1))
	done <<'M'
tx_isp_vic.c|s/^        return -EFAULT;  \/\* Binary returns -12 (EFAULT) \*\/$/        kfree(vic_dev); return -EFAULT;/
tx_isp_module.c|/^            kfree(vic_dev);$/{n;s/^            ourISPdev->vic_dev = NULL;$//}
tx_isp_module.c|s/^            kfree(vic_dev);$//
M
	echo "$n: $k mutants caught"; exit 0
fi
fail=0
fn() { awk -v f="$2" 'index($0, f) == 1 {on=1} on{print} on&&/^}/{exit}' "$1"; }
p=$(fn "$v" 'int tx_isp_vic_probe(struct platform_device *pdev)')
[ -n "$p" ] || { echo "$n: tx_isp_vic_probe not found"; exit 1; }
echo "$p" | grep -q 'kfree(vic_dev)' && { echo "$n: FAIL tx_isp_vic_probe frees the VIC object ourISPdev->vic_dev points to"; fail=1; }
echo "$p" | grep -q 'ret = tx_isp_subdev_init(pdev, sd, &vic_subdev_ops);' || { echo "$n: tx_isp_vic_probe: subdev init call not found"; fail=1; }
# the one owner: tx_isp_exit
grep -A1 '^            kfree(vic_dev);$' "$m" | grep -q '^            ourISPdev->vic_dev = NULL;$' ||
	{ echo "$n: FAIL tx_isp_exit must free the VIC object and clear ourISPdev->vic_dev"; fail=1; }
# the creator frees only its own failed allocation, before the pointer is published
c=$(fn "$v" 'int tx_isp_create_vic_device(struct tx_isp_dev *isp_dev)')
pub=$(echo "$c" | grep -n 'isp_dev->vic_dev = ' | head -1 | cut -d: -f1)
last=$(echo "$c" | grep -n 'kfree(vic_dev)' | tail -1 | cut -d: -f1)
[ -n "$pub" ] && { [ -z "$last" ] || [ "$last" -lt "$pub" ]; } ||
	{ echo "$n: FAIL tx_isp_create_vic_device frees the VIC object after publishing it (publish line ${pub:-none}, last free ${last:-none})"; fail=1; }
[ $fail -eq 0 ] && echo "$n: OK"
exit $fail
