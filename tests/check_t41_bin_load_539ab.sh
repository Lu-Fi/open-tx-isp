#!/bin/sh
# check_t41_bin_load_539ab.sh [--mutate]   (openimp #539: T41 de-lift batch fableAB 2026-12-22)
# T41 tiziano_load_parameters (our loader for stock 0x1fed0) reaches the bin manager (m_bin, 76 bytes), the 64-byte
# bin header and the per-channel bin info through struct t41_bin_manager / t41_bin_header / t41_sensor_bin_info.
# The typed form was proven by an identical object (disassembly + relocations + all section contents) against the
# raw-offset form.  Source guard: the views keep their layout and no raw offset comes back.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}; f=$D/tx_isp_t41_recovered.c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
src() {
	awk '/^int tiziano_load_parameters\(uint32_t channel, uintptr_t load_request\)$/{p=1} p{print} p&&/^}/{exit}' "$1" > "$T/fn.c"
	[ -s "$T/fn.c" ] || { echo "check_t41_bin_load_539ab: tiziano_load_parameters not found"; return 1; }
	if grep -nE '\((manager|payload|sensor_info) \+ [0-9]+\)|sensor_info\[[0-9]' "$T/fn.c"; then echo "check_t41_bin_load_539ab: raw offset in tiziano_load_parameters"; return 1; fi
	awk '/^struct t41_bin_manager \{$/,/^};$/' "$1" | tr -d '\n' | grep -q 'char version\[8\];.*char soc\[8\];.*uint8_t pad_10\[48\];.*unsigned char \*payload;.*uint32_t size;.*unsigned char \*day_params;' ||
		{ echo "check_t41_bin_load_539ab: struct t41_bin_manager layout changed (payload +64, size +68, day_params +72)"; return 1; }
	awk '/^struct t41_bin_header \{$/,/^};$/' "$1" | tr -d '\n' | grep -q 'char version\[8\];.*char soc\[8\];.*uint8_t dnw\[4\];.*uint8_t pad_14\[28\];.*uint32_t declared_size;.*uint32_t night_offset;.*uint32_t pad_38;.*uint32_t crc;' ||
		{ echo "check_t41_bin_load_539ab: struct t41_bin_header layout changed (declared_size +48, night_offset +52, crc +60)"; return 1; }
	awk '/^struct t41_sensor_bin_info \{$/,/^};$/' "$1" | tr -d '\n' | grep -q 'char version\[8\];.*char path\[72\];.*char cversion\[68\];' ||
		{ echo "check_t41_bin_load_539ab: struct t41_sensor_bin_info layout changed (path +8, cversion +80)"; return 1; }
	return 0
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	n=0
	sed 's/^    uint8_t pad_14\[28\];$/    uint8_t pad_14[24];/' "$f" > "$T/m1.c"
	sed 's/^    manager->size = (uint32_t)file_size;$/    *(uint32_t *)(manager + 68) = (uint32_t)file_size;/' "$f" > "$T/m2.c"
	for m in 1 2; do
		cmp -s "$f" "$T/m$m.c" && { echo "check_t41_bin_load_539ab: source mutant $m did not apply"; exit 1; }
		src "$T/m$m.c" >/dev/null && { echo "check_t41_bin_load_539ab: source mutant $m survived"; exit 1; }
		n=$((n + 1))
	done
	echo "check_t41_bin_load_539ab: $n/2 source mutants killed"
fi
echo "check_t41_bin_load_539ab: ok (typed bin manager / header / sensor info)"
