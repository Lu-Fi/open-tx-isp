#!/bin/sh
# check_t3x_flip_text_1909.sh [--mutate] [driver/t32]   (Lu-Fi/openimp#1909)
# "ISP FLIP MODE" of /proc/jz/isp/isp-m0 must print what the vendor prints: the MSCA mirror / flip
# (tisp_g_hv_flip), not the sensor flip mode.  With a sensor flip the vendor page says "nomal".
# 1) source: t33_info_show takes the byte from t32_tx_os_tisp_g_hv_flip and the text from
#    t32_info_flip_text, no t33_hw_flip_mode; the oracle-checked t32_isp_info_base keeps the same rule;
# 2) host: t3x_flip_text_1909_host.c (every byte against the vendor branch chain, real T33 getter);
# 3) vendor ko (T33_OEM_KO + T33_OBJDUMP or MIPS_OBJDUMP set, else SKIP): the cited instructions are there;
# --mutate: mutants of the helper and of the source rule must be caught.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
here=$(cd "$(dirname "$0")" && pwd)
d=${1:-$here/../driver/t32}
fail() { echo "check_t3x_flip_text_1909: $1"; exit 1; }
CC=${CC:-cc}
src() {	# $1 = driver dir
	awk '/^static void t33_info_show\(struct seq_file \*m\)/{f=1} f&&/^}/{f=0} f' "$1/tx_isp_t32_core.c" > "$tmp/show.c"
	grep -q 't32_tx_os_tisp_g_hv_flip(0, &fb);' "$tmp/show.c" || return 1
	grep -q '"ISP FLIP MODE CH%d : %s\\n", i, t32_info_flip_text(fb)' "$tmp/show.c" || return 1
	grep -q 't33_hw_flip_mode' "$tmp/show.c" && return 1
	grep -q 'if ((buf\[0\] & 0x14) == 0x14)' "$1/tx_isp_t32_info.h" || return 1
	return 0
}
host() {	# $1 = driver dir
	$CC -std=gnu99 -Wall -Wextra -Werror -Wno-unused-function -O2 -I"$1" -o "$tmp/h" \
		"$here/t3x_flip_text_1909_host.c" 2> "$tmp/cc.log" || { cat "$tmp/cc.log"; return 2; }
	"$tmp/h" > "$tmp/out" 2>&1
}
tmp=$(mktemp -d "${TMPDIR:-/tmp}/flip1909.XXXXXX") || exit 2
trap 'rm -rf "$tmp"' EXIT
[ -f "$d/tx_isp_t32_core.c" ] || { echo "usage: $0 [--mutate] [driver/t32]" >&2; exit 2; }
src "$d" || fail "t33_info_show does not print the MSCA mirror / flip (tisp_g_hv_flip) with t32_info_flip_text"
host "$d" || { cat "$tmp/out" 2>/dev/null; fail "host test"; }
res=$(tail -1 "$tmp/out")
ven="vendor ko SKIP (T33_OEM_KO / objdump not set)"
T33_OBJDUMP=${T33_OBJDUMP:-${MIPS_OBJDUMP:-}}
if [ -n "$T33_OEM_KO" ] && [ -f "$T33_OEM_KO" ] && [ -n "$T33_OBJDUMP" ]; then
	a=$("$T33_OBJDUMP" -t "$T33_OEM_KO" | awk '$NF=="isp_info_base"{print $1}')
	[ -n "$a" ] || fail "no isp_info_base in $T33_OEM_KO"
	"$T33_OBJDUMP" -dr --no-show-raw-insn --start-address=0x$a --stop-address=$(printf '0x%x' $((0x$a + 0x3b8))) \
		"$T33_OEM_KO" > "$tmp/dis"
	awk '/R_MIPS_LO16\ttisp_g_hv_flip/{f=1} f&&/andi\ta1,v0,0x14/{a=1} f&&a&&/andi\ta0,v0,0x4/{b=1}
	     f&&b&&/andi\tv0,v0,0x10/{c=1} /tisp_g_antiflick/{f=0} END{exit !(a&&b&&c)}' "$tmp/dis" ||
		fail "vendor isp_info_base: no 0x14 / 0x4 / 0x10 tests after tisp_g_hv_flip"
	ven="vendor ko ok"
fi
if [ "$mut" = 1 ]; then
	n=0
	while IFS='|' read -r file expr; do
		[ -n "$file" ] || continue
		n=$((n + 1)); m="$tmp/m$n"; mkdir "$m"; cp "$d"/*.h "$m"/; cp "$d/tx_isp_t32_core.c" "$m"/
		sed "$expr" "$d/$file" > "$m/$file"
		cmp -s "$d/$file" "$m/$file" && fail "mutation $n did not apply: $expr"
		if src "$m" && host "$m"; then fail "mutant $n survived: $file $expr"; fi
	done <<'MUT'
tx_isp_t32_info_flip.h|s/(b & 0x14) == 0x14/(b \& 0x14) != 0/
tx_isp_t32_info_flip.h|s/if (b & 0x04)/if (b \& 0x08)/
tx_isp_t32_info_flip.h|s/if (b & 0x10)/if (b \& 0x20)/
tx_isp_t32_info_flip.h|s/return "nomal";/return "normal";/
tx_isp_t32_core.c|s/t32_tx_os_tisp_g_hv_flip(0, &fb);/fb = (unsigned char)(t33_hw_flip_mode() << 2);/
tx_isp_t32_core.c|s/i, t32_info_flip_text(fb)/i, fb ? "mirror" : "nomal"/
tx_isp_t33_msca_api4.h|s/attr + sel \* 1984 + 80/attr + sel * 1984 + 84/
MUT
	res="$res, $n mutants die"
fi
echo "check_t3x_flip_text_1909: ok ($res, $ven)"
