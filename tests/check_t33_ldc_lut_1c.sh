#!/bin/sh
# check_t33_ldc_lut_1c.sh [driver/t32]   (Lu-Fi/openimp#935, beyond vendor, approved by the user 2026-12-01)
# Source guard on t32_ldc_online_probe (0xc00454b9, T33): after the LUT buffers are allocated the first
# physical address (word 10, +0x28) is also returned in word 7 (+0x1c), which vendor libimp 2.0.2.1 mmaps
# through /dev/mem; words 9..11 stay as the vendor. Mutants: the copy removed / moved after copy_to_user /
# taken from the wrong word must be caught.
d=${1:-$(dirname "$0")/../driver/t32}
f=$d/tx_isp_t32_core.c
[ -f "$f" ] || { echo "usage: $0 [driver/t32]" >&2; exit 2; }
tmp=$(mktemp -d) || exit 2
trap 'rm -rf "$tmp"' EXIT

guard() { # file -> 0 ok
	body=$(awk '/^static long t32_ldc_online_probe\(/{p=1} p{print} p&&/^}/{exit}' "$1")
	[ -n "$body" ] || { echo "no t32_ldc_online_probe"; return 1; }
	ln() { printf '%s\n' "$body" | grep -n -- "$1" | head -1 | cut -d: -f1; }
	t3=$(ln '#ifdef TX_ISP_T33'); a10=$(ln 'b\[10 + k\] = bi.word1;'); a7=$(ln 'b\[7\] = b\[10\];')
	b9=$(ln 'b\[9\] = size;'); ct=$(ln 'copy_to_user(')
	for v in "$t3" "$a10" "$a7" "$b9" "$ct"; do [ -n "$v" ] || { echo "missing step"; return 1; }; done
	[ "$t3" -lt "$b9" ] && [ "$b9" -lt "$a10" ] && [ "$a10" -lt "$a7" ] && [ "$a7" -lt "$ct" ] ||
		{ echo "order wrong"; return 1; }
	return 0
}

guard "$f" || { echo "FAIL check_t33_ldc_lut_1c: $f"; exit 1; }
n=0
for m in 's/^\t\tb\[7\] = b\[10\];$//' 's/b\[7\] = b\[10\];/b[7] = b[11];/' 's/b\[7\] = b\[10\];/b[8] = b[10];/'; do
	sed "$m" "$f" > "$tmp/m.c"
	cmp -s "$f" "$tmp/m.c" && { echo "FAIL mutant did not apply: $m"; exit 1; }
	guard "$tmp/m.c" >/dev/null && { echo "FAIL mutant survived: $m"; exit 1; }
	n=$((n + 1))
done
# moved after copy_to_user
awk '/^static long t32_ldc_online_probe\(/{fn=1} /^\t\tb\[7\] = b\[10\];$/{next} {print} fn&&/^\tif \(copy_to_user\(\(void __user \*\)arg, b, sizeof\(b\)\)\) \{$/&&!d{print "\t\tb[7] = b[10];"; d=1}' "$f" > "$tmp/m.c"
guard "$tmp/m.c" >/dev/null && { echo "FAIL mutant survived: moved after copy_to_user"; exit 1; }
n=$((n + 1))
echo "PASS check_t33_ldc_lut_1c ($n mutants caught)"
