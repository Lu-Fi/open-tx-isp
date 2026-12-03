#!/bin/sh
# check_t41_wdr_event_1152.sh [--mutate] [driver/t41]   (Lu-Fi/openimp #1152)
# Stock tx-isp-t41.ko (md5 4bf4e6fb) tx_isp_unlocked_ioctl sends event 0x1000008 {en, vinum} (-> ispcore_s_wdr_en ->
# tisp_s_wdr_en) from three sites, all gated by the WDR mode byte core + 868:
#   0x15828..0x15990 WDR enable (0x80045413), 0x15994..0x15a98 WDR disable (0x80045414): flag core+472+ch*4,
#     notify 0x2000013, core ops ioctl 0x1000008, notify 0x200000c, clear 5 words of *(core+360+ch*96);
#   0x15550..0x15720 WDR buffer set (0x800c5411): mode byte from the sensor WDR mode, too small buffer ->
#     flag clear + 0x1000008 {0, ch} (0x15644); WDR_OPEN (0x1c34) stores the mode byte at core + 868.
# Also: the la-only strings of tisp_s_wdr_en (asm `la`, invisible to GCC) are __used, so they do not depend on
# tisp_s_wdr_en_lifted staying in the file (review 2026-12-03 F4).
# --mutate: dropping the mode-byte gate, an event, the set-buf route or a __used must fail.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t41}
f=$d/tx_isp_t41_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t41]" >&2; exit 2; }
fnbody() { awk -v h="$2" 'index($0, h) == 1 {p=1} p{print} p&&/^}/{exit}' "$1"; }
run() {
	sw=$(fnbody "$1" 'static int t41_ioctl_wdr_switch(uintptr_t file, bool enable, uint32_t user_arg)')
	[ -n "$sw" ] || { echo "check_t41_wdr_event_1152: t41_ioctl_wdr_switch not found"; return 1; }
	for p in 'flag = (uint32_t *)(core + 472 + ch * 4);' 'if (*(uint8_t *)(core + 868) == 0)' \
		'notify(sd, T41_EVENT_SENSOR_WDR_STOP, (uintptr_t)arg);' 'core_ioctl(sd, 0x01000008U, (uintptr_t)arg);' \
		'notify(sd, T41_EVENT_SENSOR_WDR, (uintptr_t)arg);' 'info = t41_load_ptr(core + ch * 96, 360);' \
		'isp_printf(0, t41_1139_144, fn, 1153, ch, 1);' 'sd = t41_load_ptr(priv, 48);'; do
		printf '%s\n' "$sw" | grep -qF -- "$p" || { echo "check_t41_wdr_event_1152: wdr_switch lacks: $p"; return 1; }
	done
	for o in 176 272 160 280 164; do
		printf '%s\n' "$sw" | grep -qF "*(uint32_t *)(info + $o) = 0;" || { echo "check_t41_wdr_event_1152: wdr_switch does not clear info+$o"; return 1; }
	done
	grep -q 't41_wdr_flag\|t41_wdr_open_byte' "$1" && { echo "check_t41_wdr_event_1152: flag/mode byte still in private statics (stock: core+472 / core+868)"; return 1; }
	wo=$(fnbody "$1" 'static int t41_ioctl_wdr_open(uintptr_t file, uint32_t user_arg)')
	printf '%s\n' "$wo" | grep -qF 'WRITE_ONCE(*(uint8_t *)(core + 868), mode);' || { echo "check_t41_wdr_event_1152: WDR_OPEN does not store core+868"; return 1; }
	sb=$(fnbody "$1" 'static int t41_ioctl_wdr_set_buf(uintptr_t file, uint32_t user_arg)')
	for p in '*(uint8_t *)(core + 868) = (uint8_t)*(uint32_t *)(sinfo + 148);' 'isp_printf(0, t41_1139_78, fn, 1026);' \
		'core_ioctl(sd, 0x01000008U, (uintptr_t)arg);' 'isp_printf(2, t41_1139_147, fn, 1017, fn, 1017);' \
		'system_reg_write(0x1030, info.paddr);' 'system_reg_write(0x1044, need);' 'system_reg_write(0x102c, 0);'; do
		printf '%s\n' "$sb" | grep -qF -- "$p" || { echo "check_t41_wdr_event_1152: wdr_set_buf lacks: $p"; return 1; }
	done
	grep -qF 'regtrace_ret = a1 == 0x800c5411U ? t41_ioctl_wdr_set_buf(a0, a2) :' "$1" || { echo "check_t41_wdr_event_1152: 0x800c5411 not routed to t41_ioctl_wdr_set_buf"; return 1; }
	for s in t41_pf_171 t41_pf_172 t41_1139_101 t41_1139_103; do
		grep -q "^static const char $s\[\] __used " "$1" || { echo "check_t41_wdr_event_1152: la-only string $s not __used"; return 1; }
	done
	grep -qF 'if ((uint32_t)(uintptr_t)a0 >= 2)' "$1" || { echo "check_t41_wdr_event_1152: no ch >= 2 guard before tisp_s_wdr_en (beyond vendor, user OK 2026-12-03)"; return 1; }
	return 0
}
run "$f" || exit 1
echo "check_t41_wdr_event_1152: ok (WDR enable/disable/set-buf send 0x1000008 behind core+868 like stock)"
[ $mut = 1 ] || exit 0
tmp=$(mktemp); trap 'rm -f "$tmp"' EXIT
m() { sed "$1" "$f" > "$tmp"; cmp -s "$tmp" "$f" && { echo "check_t41_wdr_event_1152: mutation '$1' did not apply"; exit 1; }
	run "$tmp" >/dev/null && { echo "check_t41_wdr_event_1152: mutation '$1' not caught"; exit 1; }; }
m 's/    if (\*(uint8_t \*)(core + 868) == 0)$/    if (0)/'
m 's/^        core_ioctl(sd, 0x01000008U, (uintptr_t)arg);$/        (void)0;/'
m 's/a1 == 0x800c5411U ? t41_ioctl_wdr_set_buf(a0, a2) :/0 ? t41_ioctl_wdr_set_buf(a0, a2) :/'
m 's/^static const char t41_1139_101\[\] __used /static const char t41_1139_101[] /'
m 's/WRITE_ONCE(\*(uint8_t \*)(core + 868), mode);/(void)mode;/'
m 's/    if ((uint32_t)(uintptr_t)a0 >= 2)$/    if (0)/'
echo "check_t41_wdr_event_1152: --mutate ok"
