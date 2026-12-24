#!/bin/sh
# check_t41_ae_luma_2152.sh [--mutate]   (openimp #2152, luma part)
# T41 GetAeScenceAttr luma word (+32) = stock tisp_ae_api_get_luma (tx-isp-t41.ko 0x2b6bc, called by
# tisp_ae_api_get_scene_par 0x2bcf8, stored 0x2bd08): the 256-bin histogram mean over the zone pixel count; the old
# getter answered the own-AE mean that only the removed own AE wrote (always 0 with the vendor AE).
# Source guard (+ --mutate source mutants); oracle (T41_OEM_KO + T41_NOINL_O, unicorn/pyelftools; else SKIP):
# tools/ko_emu/oracle_t41_ae_luma_2152.py.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}; f=$D/tx_isp_t41_recovered.c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
src() {
	awk '/^static void t41_vae_scene_get\(const u32 \*info, u8 \*out\)$/{p=1} p{print} p&&/^}/{exit}' "$1" > "$T/sg.c"
	grep -q '^        tisp_ae_api_get_luma(0, &luma);$' "$T/sg.c" && grep -q '^        t41_sc_st32(out, 32, luma);' "$T/sg.c" ||
		{ echo "check_t41_ae_luma_2152: GetAeScence +32 must be tisp_ae_api_get_luma (stock 0x2bcf8 / 0x2bd08)"; return 1; }
	awk '/^static void tisp_ae_api_get_luma\(uint32_t ch, u8 \*out\)$/{p=1} p{print} p&&/^}/{exit}' "$1" > "$T/fn.c"
	[ -s "$T/fn.c" ] || { echo "check_t41_ae_luma_2152: tisp_ae_api_get_luma not found"; return 1; }
	grep -q '^        sum += i \* hist\[i\];$' "$T/fn.c" && grep -q '^    for (i = 0; i < 256; i++)$' "$T/fn.c" ||
		{ echo "check_t41_ae_luma_2152: histogram moment over 256 bins (stock 0x2b6f4..0x2b708)"; return 1; }
	[ "$(grep -o 'bank + 180[26])\|st + 87[03]0)' "$T/fn.c" | wc -l)" = 4 ] || { echo "check_t41_ae_luma_2152: pixel count = the four zone words (stock 0x2b6e0..0x2b714)"; return 1; }
	return 0
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	k=0
	for e in 's/^        sum += i \* hist\[i\];$/        sum += hist[i];/' \
		 's/^    for (i = 0; i < 256; i++)$/    for (i = 0; i < 255; i++)/' \
		 '/^static void tisp_ae_api_get_luma(uint32_t ch, u8 \*out)$/,/^}$/{/    den \*= \*(const u16 \*)(st + 8730);/d}' \
		 '/^        t41_sc_st32(out, 32, luma);/d'; do
		sed "$e" "$f" > "$T/m.c"
		cmp -s "$f" "$T/m.c" && { echo "check_t41_ae_luma_2152: source mutant did not apply: $e"; exit 1; }
		src "$T/m.c" >/dev/null && { echo "check_t41_ae_luma_2152: source mutant survived: $e"; exit 1; }
		k=$((k + 1))
	done
	echo "check_t41_ae_luma_2152: $k/$k source mutants killed"
fi
PY=${T41_UC_PY:-python3}
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_NOINL_O:-}" ] || ! "$PY" -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_ae_luma_2152: source ok, oracle SKIP (T41_OEM_KO / T41_NOINL_O / python3 unicorn+pyelftools)"
	exit 0
fi
out=$("$PY" "$H/../tools/ko_emu/oracle_t41_ae_luma_2152.py" "$T41_OEM_KO" "$T41_NOINL_O" --n "${N:-1500}" 2>&1 | tail -1)
echo "$out" | grep -q ' 0 mismatches.*never run: -$' || { echo "check_t41_ae_luma_2152: oracle FAIL: $out"; exit 1; }
echo "check_t41_ae_luma_2152: ok ($out)"
