#!/bin/sh
# check_t41_bin_loader_2158.sh [--mutate]   (openimp #2158 B2-05, B2-11)
# B2-11: tisp_init returns -EBUSY for a channel that is already initialised before it clears mscaler / copies the
#   channel config (stock 0x305b0 has no busy test).  B2-05: tiziano_load_parameters refuses a bin whose day or
#   night bank is shorter than T41_BIN_BANK_MIN (the SwitchBin minimum of t41_bin_validate).
# Source guard (+ --mutate source mutants); model (T41_NOINL_O, unicorn/pyelftools; else SKIP):
# tools/ko_emu/model_t41_tisp_init_busy_2158.py (B2-11; B2-05 is file I/O: source guard only).
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}; f=$D/tx_isp_t41_recovered.c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
src() {
	awk '/^int64_t tisp_init\(uint32_t channel, uintptr_t config, uintptr_t param_path\)$/{p=1} p{print} p&&/^}/{exit}' "$1" > "$T/i.c"
	[ -s "$T/i.c" ] || { echo "check_t41_bin_loader_2158: tisp_init not found"; return 1; }
	awk '/^    if \(\*sensor_info_slot \|\| \*params_slot\)$/{b=1; next} b==1&&/^        return -EBUSY;$/{b=2; next}
	     /memset\(\(void \*\)&mscaler, 0, sizeof\(mscaler_storage\)\);/{print (b==2 ? "ok" : "late"); exit}' "$T/i.c" | grep -qx ok ||
		{ echo "check_t41_bin_loader_2158: tisp_init -EBUSY test must come before the mscaler / par writes"; return 1; }
	awk '/tparamsP_storage\)\[channel \^ 1\]\) \{$/{b=1} b&&/^        return -EBUSY;$/{b=2} /memset\(\(void \*\)&mscaler, 0/{print (b==2 ? "ok" : "late"); exit}' "$T/i.c" | grep -qx ok ||
		{ echo "check_t41_bin_loader_2158: a second channel must be refused before the shared file buffer is reused"; return 1; }
	grep -q '^        night_offset < T41_BIN_BANK_MIN || declared_size - night_offset < T41_BIN_BANK_MIN) {$' "$1" ||
		{ echo "check_t41_bin_loader_2158: tiziano_load_parameters bank minimum (T41_BIN_BANK_MIN)"; return 1; }
	return 0
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	k=0
	for e in 's/tparamsP_storage)\[channel ^ 1\]) {$/tparamsP_storage)[channel]) {/' 's/^    if (\*sensor_info_slot || \*params_slot)$/    if (*sensor_info_slot \&\& *params_slot)/' \
		 '/^    if (\*sensor_info_slot || \*params_slot)$/,/return -EBUSY;/d' \
		 's/night_offset < T41_BIN_BANK_MIN || declared_size - night_offset < T41_BIN_BANK_MIN) {$/night_offset < T41_BIN_BANK_MIN) {/'; do
		sed "$e" "$f" > "$T/m.c"
		cmp -s "$f" "$T/m.c" && { echo "check_t41_bin_loader_2158: source mutant did not apply: $e"; exit 1; }
		src "$T/m.c" >/dev/null && { echo "check_t41_bin_loader_2158: source mutant survived: $e"; exit 1; }
		k=$((k + 1))
	done
	echo "check_t41_bin_loader_2158: $k/$k source mutants killed"
fi
PY=${T41_UC_PY:-python3}
if [ ! -r "${T41_NOINL_O:-}" ] || ! "$PY" -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_bin_loader_2158: source ok, model SKIP (T41_NOINL_O / python3 unicorn+pyelftools)"
	exit 0
fi
out=$("$PY" "$H/../tools/ko_emu/model_t41_tisp_init_busy_2158.py" "$T41_NOINL_O" --n "${N:-300}" 2>&1 | tail -1)
echo "$out" | grep -q ' 0 mismatches$' || { echo "check_t41_bin_loader_2158: model FAIL: $out"; exit 1; }
echo "check_t41_bin_loader_2158: ok ($out)"
