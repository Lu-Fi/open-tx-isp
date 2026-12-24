#!/bin/sh
# check_t23_ae_set_fps_2089.sh [--mutate] [driver/t23]   (Lu-Fi/openimp#2089)
# A runtime SetSensorFPS must reach the lifted stock AE like stock tisp_set_fps (tx-isp-t23.ko md5 8237acb1, .text
# 0x655f8) with sensor_ctrl.fps_control = sensor_fps_control (0x100c0).  Host model: the real body of
# t23_aelift_fps_sync (driver/t23/tx_isp_t23_ae_oem_glue.inc) runs against stubs; the expected words below are
# taken from the stock disassembly:
#   sensor_fps_control: attr u16 0xb4 -> ctrl u16 0x02, 0xb6 -> u16 0x04, 0xa8 -> 0x28, 0xb8 -> 0x2c, 0xdc -> 0x50,
#                       0xde -> 0x54, 0xb8 -> 0x30, 0xae -> 0x34 (u16 -> u32), returns the fps word
#   tisp_set_fps:       info 0x30 = fps, u16 0x3c/0x3e = ctrl 0x28, 0x40/0x4c = ctrl 0x2c, 0x42 = ctrl 0x34,
#                       0x56 = ctrl 0x50, 0x58 = ctrl 0x54, 0x48 = ctrl u16 0x02, 0x4a = ctrl u16 0x04,
#                       tisp_ae_ctrls+0x1c = ctrl 0x2c, +0x5c = ctrl 0x54,
#                       flicker_hz (.data 0x34a80 = 50 from the start) != 0: tiziano_deflicker_expt_tune(hz, info 0x30, u16 info 0x4a, u16 info 0x48)
# Beyond vendor: IspAeFlag[6] = 1 (one new it / gain split of a stable EV) unless the integration time is manual.
# Source guard: regtrace_t23_sensor_fps_apply calls it after the sensor took the rate.
# --mutate: every source mutant must make the model fail.
N=check_t23_ae_set_fps_2089
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); D=${1:-$H/../driver/t23}; G=$D/tx_isp_t23_ae_oem_glue.inc; C=$D/tx_isp_t23_core.c
[ -r "$G" ] && [ -r "$C" ] || { echo "$N: driver/t23 not readable"; exit 2; }
CC=${HOSTCC:-cc}
command -v "$CC" > /dev/null 2>&1 || { echo "$N: SKIP (no host cc)"; exit 0; }
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT

guard() {	# guard <core.c>
	awk '/^static int regtrace_t23_sensor_fps_apply\(/{p=1} p{print} p&&/^}/{exit}' "$1" |
		awk '/regtrace_t23_call_sensor_ioctl\(REGTRACE_TX_ISP_EVENT_SENSOR_FPS/{i=NR} /return ret;/{if(i&&!r)r=NR} /regtrace_t23_seed_sensor_caches\(/{s=NR} /t23_aelift_fps_sync\(/{f=NR} END{exit !(i && s && f && f > s && f > r)}'
}

model() {	# model <glue.inc>
	b=$(awk '/^static void t23_aelift_fps_sync\(uint32_t fps\)$/{p=1} p{print} p&&/^}/{exit}' "$1")
	[ -n "$b" ] || { echo "t23_aelift_fps_sync not found"; return 3; }
	cat > "$W/m.c" <<'EOF'
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <ucontext.h>
#include <sys/mman.h>
static uint8_t oem_sensor_ctrl[180], oem_sensor_info[156], oem_tisp_ae_ctrls[176], oem__deflick_lut[480], oem__nodes_num[4], oem_IspAeFlag[32];
static bool regtrace_t23_source_ae_oem = true, t23_aelift_ready = true;
EOF
	# the start value of the frequency: stock flicker_hz (.data 0x34a80) = 50
	grep '^static uint32_t t23_aelift_flicker_hz' "$1" >> "$W/m.c"
	cat >> "$W/m.c" <<'EOF'
static int locked;
struct mutex { int x; } t23_aelift_mutex;
static void mutex_lock(struct mutex *m) { (void)m; locked++; }
static void mutex_unlock(struct mutex *m) { (void)m; locked--; }
static unsigned char attr_buf[0x100], *attr_p = attr_buf;
static unsigned char *t23_aelift_attr(void) { return attr_p; }
static uint16_t regtrace_t23_get_le16(const unsigned char *p) { return (uint16_t)(p[0] | p[1] << 8); }
static int dfl_calls; static uint32_t dfl[6];
static void LA_tiziano_deflicker_expt(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t sp)
{ dfl_calls++; dfl[0] = a; dfl[1] = b; dfl[2] = c; dfl[3] = d;
  dfl[4] = ((uint32_t *)(uintptr_t)sp)[4]; dfl[5] = ((uint32_t *)(uintptr_t)sp)[5]; }
EOF
	printf '%s\n' "$b" >> "$W/m.c"
	cat >> "$W/m.c" <<'EOF'
static uint32_t r32(const uint8_t *b, int o) { uint32_t v; memcpy(&v, b + o, 4); return v; }
static uint32_t r16(const uint8_t *b, int o) { uint16_t v; memcpy(&v, b + o, 2); return v; }
static int bad;
static void eq(const char *what, uint32_t got, uint32_t want)
{ if (got != want) { printf("%s = 0x%x, stock 0x%x\n", what, got, want); bad = 1; } }
static void put16(int o, uint16_t v) { attr_buf[o] = v & 0xff; attr_buf[o + 1] = v >> 8; }
static void run(void)
{
	const uint32_t fps = (15u << 16) | 1u;
	int i;
	for (i = 0; i < 0x100; i++) attr_buf[i] = (uint8_t)(0x40 + i * 7);
	put16(0xa8, 0x0102); put16(0xae, 0x0304); put16(0xb4, 0x0898); put16(0xb6, 0x0465);
	put16(0xb8, 0x0461); put16(0xdc, 0x0007); put16(0xde, 0x0123);
	memset(oem_sensor_ctrl, 0xa5, sizeof(oem_sensor_ctrl));
	memset(oem_sensor_info, 0x5a, sizeof(oem_sensor_info));
	memset(oem_tisp_ae_ctrls, 0x3c, sizeof(oem_tisp_ae_ctrls));
	memset(oem_tisp_ae_ctrls + 60, 0, 4);
	t23_aelift_fps_sync(fps);
	eq("lock balance", locked, 0);
	eq("ctrl u16 0x02", r16(oem_sensor_ctrl, 0x02), 0x0898);
	eq("ctrl u16 0x04", r16(oem_sensor_ctrl, 0x04), 0x0465);
	eq("ctrl 0x28", r32(oem_sensor_ctrl, 0x28), 0x0102);
	eq("ctrl 0x2c", r32(oem_sensor_ctrl, 0x2c), 0x0461);
	eq("ctrl 0x30", r32(oem_sensor_ctrl, 0x30), 0x0461);
	eq("ctrl 0x34", r32(oem_sensor_ctrl, 0x34), 0x0304);
	eq("ctrl 0x50", r32(oem_sensor_ctrl, 0x50), 0x0007);
	eq("ctrl 0x54", r32(oem_sensor_ctrl, 0x54), 0x0123);
	eq("ctrl 0x00 untouched", r16(oem_sensor_ctrl, 0x00), 0xa5a5);
	eq("ctrl 0x20 untouched", r32(oem_sensor_ctrl, 0x20), 0xa5a5a5a5);
	eq("ctrl 0x58 untouched", r32(oem_sensor_ctrl, 0x58), 0xa5a5a5a5);
	eq("info 0x30 fps", r32(oem_sensor_info, 0x30), fps);
	eq("info 0x3c", r16(oem_sensor_info, 0x3c), 0x0102);
	eq("info 0x3e", r16(oem_sensor_info, 0x3e), 0x0102);
	eq("info 0x40", r16(oem_sensor_info, 0x40), 0x0461);
	eq("info 0x4c", r16(oem_sensor_info, 0x4c), 0x0461);
	eq("info 0x42", r16(oem_sensor_info, 0x42), 0x0304);
	eq("info 0x56", r16(oem_sensor_info, 0x56), 0x0007);
	eq("info 0x58", r16(oem_sensor_info, 0x58), 0x0123);
	eq("info 0x48", r16(oem_sensor_info, 0x48), 0x0898);
	eq("info 0x4a", r16(oem_sensor_info, 0x4a), 0x0465);
	eq("info 0x44 untouched", r32(oem_sensor_info, 0x44), 0x5a5a5a5a);
	eq("info 0x54 untouched", r16(oem_sensor_info, 0x54), 0x5a5a);
	eq("ae_ctrls 0x1c", r32(oem_tisp_ae_ctrls, 0x1c), 0x0461);
	eq("ae_ctrls 0x5c", r32(oem_tisp_ae_ctrls, 0x5c), 0x0123);
	eq("ae_ctrls 0x18 untouched", r32(oem_tisp_ae_ctrls, 0x18), 0x3c3c3c3c);
	eq("ae_ctrls 0x20 untouched", r32(oem_tisp_ae_ctrls, 0x20), 0x3c3c3c3c);
	eq("deflicker calls", dfl_calls, 1);
	eq("deflicker hz", dfl[0], 50); eq("deflicker fps", dfl[1], fps);
	eq("deflicker vts", dfl[2], 0x0465); eq("deflicker hts", dfl[3], 0x0898);
	eq("deflicker 16(sp) lut", dfl[4], (uint32_t)(uintptr_t)oem__deflick_lut);
	eq("deflicker 20(sp) nodes", dfl[5], (uint32_t)(uintptr_t)oem__nodes_num);
	/* beyond vendor: one new it / gain split of the stable EV, not with a manual it */
	eq("IspAeFlag[6]", r32(oem_IspAeFlag, 24), 1);
	eq("IspAeFlag[5]", r32(oem_IspAeFlag, 20), 0); eq("IspAeFlag[7]", r32(oem_IspAeFlag, 28), 0);
	memset(oem_IspAeFlag, 0, sizeof(oem_IspAeFlag)); oem_tisp_ae_ctrls[60] = 1; t23_aelift_fps_sync(fps);
	eq("manual it: IspAeFlag[6]", r32(oem_IspAeFlag, 24), 0);
	oem_tisp_ae_ctrls[60] = 0;
	/* flicker_hz 0: no LUT rebuild */
	dfl_calls = 0; t23_aelift_flicker_hz = 0; t23_aelift_fps_sync(fps);
	eq("deflicker calls with hz 0", dfl_calls, 0);
	/* lift not running: nothing changes (t23_aelift_init fills it) */
	memset(oem_IspAeFlag, 0, sizeof(oem_IspAeFlag));
	memset(oem_sensor_info, 0x5a, sizeof(oem_sensor_info)); t23_aelift_ready = false; t23_aelift_flicker_hz = 60;
	t23_aelift_fps_sync(fps);
	eq("not ready: IspAeFlag[6]", r32(oem_IspAeFlag, 24), 0);
	eq("not ready: info 0x30", r32(oem_sensor_info, 0x30), 0x5a5a5a5a); eq("not ready: deflicker", dfl_calls, 0);
	eq("lock balance 2", locked, 0);
}
/* the lift packs stack and object addresses into 32-bit words (MIPS32): run on a stack below 4 GiB, -no-pie */
static ucontext_t uc_main, uc_run;
int main(void)
{
	void *stk = mmap(NULL, 1 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
	if (stk == MAP_FAILED || (uintptr_t)oem__deflick_lut > 0xffffffffu) { printf("no low stack / pie\n"); return 3; }
	getcontext(&uc_run); uc_run.uc_stack.ss_sp = stk; uc_run.uc_stack.ss_size = 1 << 20; uc_run.uc_link = &uc_main;
	makecontext(&uc_run, run, 0); swapcontext(&uc_main, &uc_run);
	return bad;
}
EOF
	"$CC" -O1 -w -no-pie -o "$W/m" "$W/m.c" > "$W/cc.log" 2>&1 || { head -5 "$W/cc.log"; return 4; }
	"$W/m"
}

guard "$C" || { echo "$N: FAILED (regtrace_t23_sensor_fps_apply does not call t23_aelift_fps_sync after the accepted rate + attr sync)"; exit 1; }
out=$(model "$G"); rc=$?
[ $rc = 0 ] || { printf '%s\n' "$out"; echo "$N: FAILED (rc $rc)"; exit 1; }
echo "$N: ok (t23_aelift_fps_sync = stock sensor_fps_control + tisp_set_fps on the lifted sensor_ctrl / sensor_info / tisp_ae_ctrls, deflicker LUT)"
[ $mut = 1 ] || exit 0
k=0; n=0
S='/^static void t23_aelift_fps_sync(uint32_t fps)$/,/^}/'
while IFS='|' read -r lbl f m; do
	[ -n "$lbl" ] || continue
	n=$((n + 1))
	if [ "$f" = c ]; then
		sed "$m" "$C" > "$W/mut"; cmp -s "$W/mut" "$C" && { echo "$N: mutation $lbl does not apply"; exit 1; }
		if guard "$W/mut"; then echo "$N: mutation $lbl survived"; else k=$((k + 1)); echo "$N: mutation $lbl killed (guard)"; fi
		continue
	fi
	if [ "$f" = a ]; then sed "$m" "$G" > "$W/mut"; else sed "$S$m" "$G" > "$W/mut"; fi; cmp -s "$W/mut" "$G" && { echo "$N: mutation $lbl does not apply"; exit 1; }
	o=$(model "$W/mut"); r=$?
	if [ $r = 1 ]; then k=$((k + 1)); echo "$N: mutation $lbl killed ($(printf '%s\n' "$o" | head -1))"
	else echo "$N: mutation $lbl survived (rc $r)"; fi
done <<'MUT'
no_call|c|/^static int regtrace_t23_sensor_fps_apply(/,/^}/{/t23_aelift_fps_sync(/,/packed);/d}
ctrl02|g|s/(sc + 0x02) = regtrace_t23_get_le16(attr + 0xb4)/(sc + 0x02) = regtrace_t23_get_le16(attr + 0xb6)/
ctrl04|g|s/(sc + 0x04) = regtrace_t23_get_le16(attr + 0xb6)/(sc + 0x04) = regtrace_t23_get_le16(attr + 0xb4)/
ctrl28|g|s/(sc + 0x28) = regtrace_t23_get_le16(attr + 0xa8)/(sc + 0x28) = regtrace_t23_get_le16(attr + 0xaa)/
ctrl2c|g|s/(sc + 0x2c) = regtrace_t23_get_le16(attr + 0xb8)/(sc + 0x2c) = regtrace_t23_get_le16(attr + 0xba)/
ctrl50|g|s/(sc + 0x50) = regtrace_t23_get_le16(attr + 0xdc)/(sc + 0x50) = regtrace_t23_get_le16(attr + 0xde)/
ctrl54|g|s/(sc + 0x54) = regtrace_t23_get_le16(attr + 0xde)/(sc + 0x54) = regtrace_t23_get_le16(attr + 0xdc)/
ctrl30|g|s/(sc + 0x30) = regtrace_t23_get_le16(attr + 0xb8)/(sc + 0x30) = regtrace_t23_get_le16(attr + 0xa8)/
ctrl34|g|s/(sc + 0x34) = regtrace_t23_get_le16(attr + 0xae)/(sc + 0x34) = regtrace_t23_get_le16(attr + 0xac)/
info30|g|s/(si + 0x30) = fps;/(si + 0x30) = fps + 1;/
info3c|g|s/(si + 0x3c) = (uint16_t)\*(uint32_t \*)(void \*)(sc + 0x28)/(si + 0x3c) = (uint16_t)*(uint32_t *)(void *)(sc + 0x2c)/
info3e|g|{/(si + 0x3e) = /d}
info40|g|{/(si + 0x40) = /d}
info4c|g|s/(si + 0x4c) = (uint16_t)\*(uint32_t \*)(void \*)(sc + 0x2c)/(si + 0x4c) = (uint16_t)*(uint32_t *)(void *)(sc + 0x30) + 1/
ae1c|g|s/c\[7\] = /c[6] = /
ae5c|g|s/c\[23\] = \*(uint32_t \*)(void \*)(sc + 0x54)/c[23] = *(uint32_t *)(void *)(sc + 0x50)/
info42|g|{/(si + 0x42) = /d}
info56|g|{/(si + 0x56) = /d}
info48|g|{/(si + 0x48) = /d}
info58|g|{/(si + 0x58) = /d}
info4a|g|{/(si + 0x4a) = /d}
no_dfl|g|s/if (t23_aelift_flicker_hz) {/if (0) {/
dfl_always|g|s/if (t23_aelift_flicker_hz) {/if (1) {/
dfl_vts_hts|g|s/(si + 0x4a),$/(si + 0x48),/
dfl_lut|g|s/stk\[4\] = (uint32_t)(uintptr_t)oem__deflick_lut;/stk[5] = (uint32_t)(uintptr_t)oem__deflick_lut;/
no_ready_gate|g|s/if (!t23_aelift_ready || !attr)/if (!attr)/
no_split|g|{/oem_IspAeFlag)\[6\] = 1;/d}
split_manual|g|s/if (!c\[15\])/if (1)/
split_flag5|g|s/oem_IspAeFlag)\[6\]/oem_IspAeFlag)[5]/
hz_start_0|a|s/^static uint32_t t23_aelift_flicker_hz = 50;/static uint32_t t23_aelift_flicker_hz;/
no_unlock|g|{/^out:$/,/^}/{/mutex_unlock/d}}
MUT
[ $k = $n ] && [ $n -gt 0 ] || { echo "$N --mutate: FAILED ($k of $n mutations killed)"; exit 1; }
echo "$N --mutate: $k/$n source mutations killed"
