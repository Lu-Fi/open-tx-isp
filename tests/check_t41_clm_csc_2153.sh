#!/bin/sh
# check_t41_clm_csc_2153.sh [--mutate]   (openimp #2153)
# T41 SetISPCSCAttr refreshes the CLM CSC parameters like stock tisp_set_csc_attr (0x6c62c: csc set, ccm / bcsh /
# clm refresh_by_csc): tisp_clm_refresh_by_csc (stock 0x652dc: tisp_csc_api_get(ch, clm_info + 4),
# tisp_clm_write_csc_para) runs after the CCM / BCSH refresh of t41_tuning_csc.
# Source guard (+ --mutate source mutants); oracle (T41_OEM_KO + T41_NOINL_O, unicorn/pyelftools; else SKIP):
# tools/ko_emu/oracle_t41_clm_csc_2153.py.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}; f=$D/tx_isp_t41_recovered.c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
src() {
	awk '/^static int t41_tuning_csc\(unsigned int channel, unsigned int is_get,$/{p=1} p{print} p&&/^}/{exit}' "$1" > "$T/csc.c"
	awk '/t41_bcsh_update\(/{b=1} b&&/^    tisp_clm_refresh_by_csc\(0\);/{print "ok"; exit}' "$T/csc.c" | grep -q ok ||
		{ echo "check_t41_clm_csc_2153: the CSC set must refresh the CLM after CCM / BCSH (stock 0x6c668)"; return 1; }
	awk '/^int32_t tisp_clm_refresh_by_csc\(uint32_t channel\)$/{p=1} p{print} p&&/^}/{exit}' "$1" > "$T/fn.c"
	[ -s "$T/fn.c" ] || { echo "check_t41_clm_csc_2153: tisp_clm_refresh_by_csc not found"; return 1; }
	grep -q 'tisp_csc_api_get(0, (uint32_t)(uintptr_t)(info + 4));' "$T/fn.c" || { echo "check_t41_clm_csc_2153: csc get into clm_info + 4 (stock 0x65304)"; return 1; }
	grep -q 'vae_tisp_clm_write_csc_para(' "$T/fn.c" || { echo "check_t41_clm_csc_2153: tisp_clm_write_csc_para (stock 0x65318)"; return 1; }
	return 0
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	k=0
	for e in '/^    tisp_clm_refresh_by_csc(0);/d' \
		 '/^int32_t tisp_clm_refresh_by_csc(uint32_t channel)$/,/^}$/{/tisp_csc_api_get(0, /d}' \
		 '/^int32_t tisp_clm_refresh_by_csc(uint32_t channel)$/,/^}$/{s/(info + 4));/(info + 8));/}' \
		 '/^int32_t tisp_clm_refresh_by_csc(uint32_t channel)$/,/^}$/{/vae_tisp_clm_write_csc_para(/d}'; do
		sed "$e" "$f" > "$T/m.c"
		cmp -s "$f" "$T/m.c" && { echo "check_t41_clm_csc_2153: source mutant did not apply: $e"; exit 1; }
		src "$T/m.c" >/dev/null && { echo "check_t41_clm_csc_2153: source mutant survived: $e"; exit 1; }
		k=$((k + 1))
	done
	echo "check_t41_clm_csc_2153: $k/$k source mutants killed"
fi
PY=${T41_UC_PY:-python3}
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_NOINL_O:-}" ] || ! "$PY" -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_clm_csc_2153: source ok, oracle SKIP (T41_OEM_KO / T41_NOINL_O / python3 unicorn+pyelftools)"
	exit 0
fi
out=$("$PY" "$H/../tools/ko_emu/oracle_t41_clm_csc_2153.py" "$T41_OEM_KO" "$T41_NOINL_O" --n "${N:-400}" 2>&1 | tail -1)
echo "$out" | grep -q ' 0 mismatches.*never run: -$' || { echo "check_t41_clm_csc_2153: oracle FAIL: $out"; exit 1; }
echo "check_t41_clm_csc_2153: ok ($out)"
