#!/bin/sh
# check_t41_dn_ratio_2538.sh [--mutate] [driver/t41]   (openimp #2538)
# The strengths of SetModule_Ratio stay across a T41 day/night switch (beyond vendor: stock tisp_s_{drc,dpc,mdns,defog}_ratio
# 0x537d4 / 0x3ed58 / 0x56aa4 / 0x4c480 run from tisp_s_module_ratio_attr only).  Host run of the real t41_ratio_user(),
# t41_dn_ratio_reapply() and t41_vae_dn_poll(); source guard: the bank worker calls it after the block refreshes.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); d=${1:-$H/../driver/t41}; f=$d/tx_isp_t41_recovered.c; n=check_t41_dn_ratio_2538
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
cat > "$W/t.c" <<'C'
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
typedef uint32_t u32; typedef uint8_t u8;
#define __aligned(x)
#define EBUSY 16
#define BIT(x) (1U << (x))
#define READ_ONCE(x) (x)
#define xchg(p, v) __extension__ ({ u32 o_ = *(p); *(p) = (v); o_; })
#define T41_DPC_RATIO_NEUTRAL 128
enum { TX_ISP_TUNING_T41_RATIO_SINTER, TX_ISP_TUNING_T41_RATIO_TEMPER, TX_ISP_TUNING_T41_RATIO_DRC, TX_ISP_TUNING_T41_RATIO_DPC, TX_ISP_TUNING_T41_RATIO_DEFOG };
static uint32_t tisp_tattr, t41_dn_frame_pending, t41_dn_frame_count; static u32 tisp_par_info_storage[4];
static struct { uint32_t paddr; } t41_mdns_buf_info[2]; static char lg[200];
static int t41_tuning_mutex, t41_tuning_open_mutex, slept, bad;
static int mutex_trylock(int *m) { if (*m) return 0; *m = 1; return 1; }
static void mutex_lock(int *m) { if (*m) bad = 1; *m = 1; }
static void mutex_unlock(int *m) { if (!*m) bad = 1; *m = 0; }
static void msleep(int m) { slept++; }
#define L(...) do { if (!t41_tuning_open_mutex) bad = 1; sprintf(lg + strlen(lg), __VA_ARGS__); } while (0)
static int t41_drc_ratio_apply(unsigned r) { L("r%u ", r); return 0; }
static int t41_dpc_ratio_apply(unsigned r) { L("p%u ", r); return -5; }
static int tisp_s_mdns_ratio(uint32_t c) { L("m "); return 7; }
static int t41_dfg_ratio_apply(void) { L("f "); return 0; }
static void tisp_ae_set_hardware_param(int c) { }
static void vae_tisp_ae_clac_deflicker_cfg(u32 a, u32 b, u32 c, u32 d, u32 e) { }
static void t41_dfg_dn_params_refresh(u32 a, u32 b, u32 c, u32 d) { strcat(lg, "F "); }
#include "fn.h"
static u8 *t; static unsigned char cache[1400];
static void set(int u, uint32_t en, u8 v) { *(u32 *)(void *)(t + 184 + 8 * u) = en; t[188 + 8 * u] = v; }
static int is(int r, int want, const char *w)
{
	int b = r != want || strcmp(lg, w) || t41_tuning_open_mutex;
	if (b) printf("got %d '%s' want %d '%s'\n", r, lg, want, w);
	lg[0] = 0; return b;
}
int main(void)
{
	int i;
	t = mmap((void *)0x10000000, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
	bad |= is(t41_dn_ratio_reapply(), 0, "");
	tisp_tattr = (uint32_t)(uintptr_t)t;
	for (i = 0; i < 5; i++) set(i, 0, 128);
	bad |= is(t41_dn_ratio_reapply(), 0, "");
	set(0, 1, 3); set(4, 1, 4); set(2, 1, 255); bad |= is(t41_dn_ratio_reapply(), 0, "r255 ");
	set(1, 1, 90); bad |= is(t41_dn_ratio_reapply(), 0, "r255 ");	/* temper block not running */
	t41_mdns_buf_info[0].paddr = 1; bad |= is(t41_dn_ratio_reapply(), 0, "r255 m ");
	set(3, 1, 7); set(2, 1, 128); bad |= is(t41_dn_ratio_reapply(), -5, "p7 m ");
	bad |= t41_tuning_mutex; t41_tuning_mutex = 1; bad |= is(t41_dn_ratio_reapply(), -EBUSY, ""); bad |= slept > 200;
	t41_tuning_mutex = 0;
	t41_vae_dn_poll(cache); bad |= is(0, 0, "");
	t41_dn_frame_pending = BIT(31) | 1; t41_vae_dn_poll(cache); bad |= is(0, 0, "F ");
	t41_tuning_open_mutex = 1; t41_vae_dn_poll(cache); t41_tuning_open_mutex = 0; bad |= is(0, 0, "");	/* busy: next frame */
	t41_vae_dn_poll(cache); bad |= is(0, 0, "f "); t41_vae_dn_poll(cache); bad |= is(0, 0, "");
	set(4, 1, 128); t41_dn_frame_pending = BIT(31); t41_vae_dn_poll(cache); t41_vae_dn_poll(cache); bad |= is(0, 0, "F ");
	return bad;
}
C
fnb() { awk -v s="$2" 'index($0, s) == 1 && !/;$/{p=1} p{print} p&&/^}/{exit}' "$1"; }
check() {
	{ fnb "$1" 'static u8 t41_ratio_user('; fnb "$1" 'static int t41_dn_ratio_reapply('; grep '^static bool t41_dn_defog_ratio;' "$1"
	  fnb "$1" 'static void t41_vae_dn_poll('; } > "$W/fn.h"
	${CC:-cc} -w -I"$W" -o "$W/t" "$W/t.c" 2>/dev/null && timeout 20 "$W/t" || return 1
	fnb "$1" 'static void t41_dn_bank_workfn(' | awk '/T41_DN_STEP\(3, /{a=NR} /T41_DN_STEP\(10, /{b=NR} /T41_DN_STEP\(15, /{c=NR}
		/mutex_unlock\(&t41_tmo_map_lock\)/{u=NR} /^\tr = t41_dn_ratio_reapply\(\);/{x=NR} END{exit !(a&&b&&c&&u&&x>a&&x>b&&x>c&&x>u)}'
}
check "$f" || { echo "$n: FAIL"; exit 1; }
if [ $mut = 1 ]; then
	k=0
	while IFS= read -r m; do
		sed "$m" "$f" > "$W/m.c"; cmp -s "$f" "$W/m.c" && { echo "$n: mutation did not apply: $m"; exit 1; }
		if check "$W/m.c" > /dev/null 2>&1; then echo "$n: mutant not caught: $m"; exit 1; fi
		k=$((k + 1))
	done <<'M'
s/^	r = t41_dn_ratio_reapply();.*/	r = 0;/
s/^		ret = t41_drc_ratio_apply(v);/		ret = 0;/
s/^		r = t41_dpc_ratio_apply(v);/		r = 0;/
s/^		r = tisp_s_mdns_ratio(0);/		r = 0;/
s/ != T41_DPC_RATIO_NEUTRAL && t41_mdns_buf_info\[0\].paddr)/ != T41_DPC_RATIO_NEUTRAL)/
s/^		if (++n > 100)$/		if (++n > 100000)/
s/^	t41_dn_defog_ratio = true;.*/	;/
s/^		t41_dn_defog_ratio = false;/		;/
s/(t + 184 + unit \* 8) ? t\[188 + unit \* 8\]/(t + 184 + unit * 8) ? t[189 + unit * 8]/
M
	echo "$n: $k mutants caught"
fi
echo "$n: OK"
