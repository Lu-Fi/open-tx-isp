#!/bin/sh
# t40_gsm_1565.sh [--mutate]: host guard for the T40 GSM histogram path in driver/t40/tx_isp_t40_recovered.c
# (openimp #1565: tisp_gsm_main_init .. tisp_gsm_sec_process + fix_point_mult2/div) against frozen stock hashes
# (t40_gsm_1565/expected.txt, tools/gen_t40_gsm_1565.py); the Unicorn oracle is t40_gsm_1565_oracle.sh.
# Also checks that tisp_main_init runs tisp_gsm_main_init before tisp_tstp_main_init.  --mutate: mutants must fail.
set -e
H=$(cd "$(dirname "$0")" && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
SRC="$H/../driver/t40/tx_isp_t40_recovered.c"
extract() {
	awk '/^\/\* OEM tisp_gsm_main_init \(b311092b 0x70798\) \*\/$/ {f=1} f {print} f && /^int32_t tisp_gsm_sec_process\(void\)$/ {g=1} g && /^}/ {exit}' "$1"
	for fn in fix_point_mult2 fix_point_div; do
		awk -v fn="$fn" '$0 ~ "^int64_t " fn "\\(int32_t shift[^;]*\\)$" {f=1} f {print} f && /^}/ {exit}' "$1"
	done
}
extract "$SRC" > "$T/t40_gsm.c"
grep -q '^int32_t tisp_gsm_sec_process(void)$' "$T/t40_gsm.c" && grep -q '^int64_t fix_point_div(' "$T/t40_gsm.c" ||
	{ echo "t40_gsm_1565: functions not found"; exit 1; }
wire() {
	awk '/^int64_t tisp_main_init\(uintptr_t a0, uint32_t a1\)$/ {f=1} f && /tisp_gsm_main_init\(\);/ {g=NR} f && /subret = tisp_tstp_main_init\(\);/ {t=NR} f && /^}/ {exit} END {exit !(g && t && g < t)}' "$1"
}
wire "$SRC" || { echo "t40_gsm_1565: tisp_main_init does not run tisp_gsm_main_init before tisp_tstp_main_init"; exit 1; }
$CC -O1 -Wall -Wextra -Werror -Wno-unused-function -I"$T" -o "$T/host" "$H/t40_gsm_1565/host.c"
"$T/host" "$H/t40_gsm_1565/expected.txt"
[ "${1:-}" = --mutate ] || exit 0
sed 's/^    tisp_gsm_main_init();$/    (void)0;/' "$SRC" > "$T/w.c"
if cmp -s "$T/w.c" "$SRC" || wire "$T/w.c"; then echo "t40_gsm_1565: mutant no_wire survived"; exit 1; fi
n=1
while IFS='|' read -r name expr; do
	[ -n "$name" ] || continue
	sed "$expr" "$T/t40_gsm.c" > "$T/m.c"
	if cmp -s "$T/m.c" "$T/t40_gsm.c"; then echo "t40_gsm_1565: mutant $name did not apply"; exit 1; fi
	mkdir -p "$T/m"; cp "$T/m.c" "$T/m/t40_gsm.c"
	$CC -O1 -w -I"$T/m" -o "$T/mut" "$H/t40_gsm_1565/host.c"
	if "$T/mut" "$H/t40_gsm_1565/expected.txt" > /dev/null; then echo "t40_gsm_1565: mutant $name survived"; exit 1; fi
	n=$((n + 1))
done <<'M'
init_reg|s/system_reg_write(0x1b060, 0x4080);/system_reg_write(0x1b064, 0x4080);/
init_event|s/tisp_event_set_cb(0, 20,/tisp_event_set_cb(0, 21,/
single_mask|s/m + ((uint32_t)system_reg_read(0x501b8) \& 0x3fffffU)/m + (uint32_t)system_reg_read(0x501b8)/
dual_shift|s/0x3fffffU) << 1;/0x3fffffU) << 2;/
dual_ack|s/uint32_t ack = sec ? 0x1b040 : 0x1b000;/uint32_t ack = sec ? 0x1b000 : 0x1b040;/
irq_single|s/    if (mode == 1) {/    if (mode == 2) {/
irq_push|s/if (mode == 1 || main_ready == 1) {/if (mode == 1 \&\& main_ready == 1) {/
irq_chn|s/tisp_event_push(1, (uintptr_t)ev);/tisp_event_push(0, (uintptr_t)ev);/
range_last|s/for (i = edge\[3\]; i < 256; i++)/for (i = edge[3]; i < 255; i++)/
range_edge|s/for (i = edge\[1\]; i < edge\[2\]; i++)/for (i = edge[1]; i <= edge[2]; i++)/
empty|s/range\[0\] = 0xffff;/range[0] = 0xfffe;/
rest|s/range\[0\] = 0xffff - range\[4\] - (range\[1\] + range\[2\] + range\[3\]);/range[0] = 0xffff - (range[1] + range[2] + range[3]);/
scale|s/fix_point_mult2(0, 0, (int32_t)range\[k\], 0, 0xffff, 0)/fix_point_mult2(0, 0, (int32_t)range[k], 0, 0xfff0, 0)/
edge_copy|s/#define T40_GSM_EDGE_COPY 8U/#define T40_GSM_EDGE_COPY 4U/
last_len|s/memcpy(tisp_gsm_sec_hist_last + 0x400, tisp_gsm_sec_hist + 0x400, 0x14);/memcpy(tisp_gsm_sec_hist_last + 0x400, tisp_gsm_sec_hist + 0x400, 0x10);/
M
echo "t40_gsm_1565: $n mutants killed"
