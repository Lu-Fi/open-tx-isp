#!/bin/sh
# check_t40_mask_word_2468.sh [--mutate] [driver/t40]   (Lu-Fi/openimp #2468, #2471)
# The privacy mask enable word 0x16014 has one writer, Tzn_Msca_Shd_mask, as in stock tx-isp-t40.ko (0x6cc1c is the only
# place that builds the address).  The scaler programming wrote 0 to it in the running frame and put the channel enable
# bits into its shadow, so masks were missing or removed ones came back.  The size of a block depends on its enable
# byte only (stock lbu 0x6cb5c), not on the 32-bit word that takes in the left position.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t40}
V=$d/tx_isp_t40_recovered.c
[ -f "$V" ] || { echo "usage: $0 [--mutate] [driver/t40]" >&2; exit 2; }
T=$(mktemp -d) || exit 2
trap 'rm -rf "$T"' EXIT
check() { # source
	# comments off, then every statement that names the register together with a write call
	sed 's://.*$::' "$1" | awk '
	{ l = $0
	  while (1) {
		if (c) { k = index(l, "*/"); if (!k) { l = ""; break } l = substr(l, k + 2); c = 0 }
		k = index(l, "/*"); if (!k) break
		r = substr(l, k + 2); l0 = substr(l, 1, k - 1); m = index(r, "*/")
		if (m) l = l0 " " substr(r, m + 2); else { l = l0; c = 1; break }
	  }
	  if (l ~ /^[a-z].*\(/ && l !~ /;[ \t]*$/) f = l
	  s = s " " l
	  if (l ~ /[;{}]/) {
		if (tolower(s) ~ /0x16014/ && s ~ /(write|shadow_pair|writel|cpuwrite)[a-z0-9_]*[ \t]*\(/) {
			if (f ~ /Tzn_Msca_Shd_mask\(/) own++; else { print "FAIL: 0x16014 is written outside Tzn_Msca_Shd_mask: " s; bad = 1 } }
		if (f ~ /Tzn_Msca_Shd_mask\(/ && s ~ /unit \+ 0x24\)/) { if (s ~ /\*\(uint8_t \*\)/) en++; else { print "FAIL: enable not read as a byte: " s; bad = 1 } }
		s = "" }
	}
	END { if (own != 1) { print "FAIL: " own + 0 " writers in Tzn_Msca_Shd_mask, 1 expected"; bad = 1 }
	      if (en != 1) { print "FAIL: enable byte test not found"; bad = 1 } exit bad }'
}
check "$V" || exit 1
if [ $mut = 1 ]; then
	n=0
	while IFS= read -r s; do
		n=$((n + 1)); sed "$s" "$V" > "$T/m.c"
		cmp -s "$V" "$T/m.c" && { echo "mutant $n did not apply: $s"; exit 1; }
		check "$T/m.c" > "$T/out" && { echo "mutant $n alive: $s"; exit 1; }
	done <<-'M'
	s/^    regtrace_core_read(0x16014, /    regtrace_core_write(0x16014, 0);\n&/
	s/^    ret = regtrace_core_write(REGTRACE_T40_MSCA_WORK_CFG_REG, scale_bits);/    ret = regtrace_core_write(0x16014U, active_mask);\n&/
	s/^    ret = regtrace_core_write(REGTRACE_T40_MSCA_WORK_CFG_REG, scale_bits);/    ret = regtrace_core_write(\n        0x16014U, active_mask);\n&/
	s/channel_base + 0x16014/channel_base + 0x16018/
	s/\*(uint8_t \*)((char \*)unit + 0x24)/*(uint32_t *)((char *)unit + 0x24)/
	M
	echo "mutants: $n/$n killed"
fi
echo "check_t40_mask_word_2468: ok"
