#!/bin/sh
# check_t41_antiflick_keep_2579.sh [--mutate]   (openimp #2579)
# The anti-flicker request of the application stays when the driver replaces the parameter bank (day/night switch, sensor
# restart).  Before, the bank copy that follows SetISPRunningMode wiped it and the AE ran without the 10 ms floor (T41 .34:
# timps sets 50 Hz at every start, /proc read "disable freq: 0").  Beyond vendor: stock tisp_day_or_night_event 0x6ba10
# copies the bank over the words of tisp_ae_api_set_antiflick 0x2b798 too.
# Host run of the real set / get / poll / apply; source: the three places that touch the request.
mut=0; [ "$1" = --mutate ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); f=$H/../driver/t41/tx_isp_t41_recovered.c; n=check_t41_antiflick_keep_2579
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
cat > "$W/t.c" <<'C'
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64; typedef int32_t s32;
#define __aligned(x) __attribute__((aligned(x)))
#define BIT(x) (1U << (x))
#define EINVAL 22
#define EOPNOTSUPP 95
#define READ_ONCE(x) (x)
#define WRITE_ONCE(x, v) ((x) = (v))
#define smp_wmb() do { } while (0)
#define xchg(p, v) __extension__ ({ u32 o_ = *(p); *(p) = (v); o_; })
#define t41_kernel_data_ptr(p) ((p) != NULL)
struct tx_isp_tuning_t41_antiflicker { u32 mode; u8 frequency; u8 reserved[3]; };
struct t41_safe_sensor_limits { u32 height, fps, maximum; };
static int t41_vendor_ae = 1, t41_safe_ae_controller = 1, tables;
static u32 t41_ae_antiflicker_request = ~0U, t41_ae_flicker_frequency_hz, t41_ae_flicker_floor_lines;
static u32 t41_vae_antiflick_user, t41_vae_antiflick_pending, ae_info[2];
static int t41_safe_sensor_limits_get(u32 c, struct t41_safe_sensor_limits *s) { (void)c; (void)s; return -1; }
static int tx_isp_flicker_policy_floor(u32 a, u32 b, u32 c, u32 d, u32 e, u32 g, u32 *f)
{ (void)a; (void)b; (void)c; (void)d; (void)e; (void)g; *f = 0; return -1; }
static u64 vae_tisp_ae_clac_deflicker_cfg(u32 a, u32 b, u32 c, u32 d, u32 e) { (void)a; (void)b; (void)c; (void)d; (void)e; tables++; return 0; }
#include "fn.inc"
static u8 bank[2320] __aligned(8), cache[1672] __aligned(8); static u32 info[4]; static int bad;
static void is(int line, u32 mode, u32 freq)
{
	struct tx_isp_tuning_t41_antiflicker a = { 9, 9, { 0 } };

	if (tisp_g_antiflick(0, (uintptr_t)&a) || a.mode != mode || a.frequency != freq) { bad = 1; printf("line %d: got %u/%u want %u/%u\n", line, a.mode, a.frequency, mode, freq); }
}
static int set(u32 mode, u8 freq) { struct tx_isp_tuning_t41_antiflicker a = { mode, freq, { 0 } }; return tisp_s_antiflick(0, (uintptr_t)&a); }
#define IS(m, f) is(__LINE__, m, f)
static void new_bank(void)	/* what the worker does: copy, then the hook under test */
{
	memset(bank, 0, sizeof(bank));
#include "hook.inc"
}
int main(void)
{
	int i;

	info[0] = (u32)(uintptr_t)bank; ae_info[0] = (u32)(uintptr_t)info;
	new_bank(); t41_vae_antiflick_poll(info, cache); IS(0, 0); if (tables) bad = 1;	/* never set: the bin decides */
	if (set(1, 50)) bad = 1;
	IS(1, 50); t41_vae_antiflick_poll(info, cache); IS(1, 50); if (tables != 1) bad = 1;
	t41_vae_antiflick_poll(info, cache); if (tables != 1) bad = 1;
	for (i = 0; i < 3; i++) { new_bank(); IS(1, 50); t41_vae_antiflick_poll(info, cache); IS(1, 50); if (tables != 2 + i) bad = 1; }
	if (set(2, 60)) bad = 1;
	new_bank(); t41_vae_antiflick_poll(info, cache); IS(2, 60);
	bank[1952] = 1; if (set(0, 0)) bad = 1;
	t41_vae_antiflick_poll(info, cache); IS(0, 0); bank[1952] = 1; bank[1954] = 1; bank[1652] = 50; IS(1, 50);
	t41_vae_antiflick_pending = 1; t41_vae_antiflick_poll(info, cache); IS(0, 0);	/* "off" is a request too */
	t41_vae_antiflick_user = 0; bank[1952] = 1; bank[1654] = 0; IS(1, 50);
	if (set(1, 55) != -EINVAL || t41_vae_antiflick_user) bad = 1;
	return bad;
}
C
fn() { awk -v h="$2" 'index($0, h) == 1 && !/;$/ {p=1} p{print} p&&/^}/{exit}' "$1"; }
run() {	# $1 source
	{ awk '/T41-VAE-ANTIFLICK-BEGIN/{p=1;next} /T41-VAE-ANTIFLICK-END/{p=0} p' "$1"; fn "$1" 'static void t41_vae_antiflick_poll('
	  fn "$1" 'int32_t tisp_g_antiflick('; fn "$1" 'int32_t tisp_s_antiflick('; } > "$W/fn.inc"
	fn "$1" 'static void t41_dn_bank_workfn(' > "$W/w.inc"
	awk '/tisp_params_copy\(0, bank/{c=1} c && /if \(READ_ONCE\(t41_vae_antiflick_user\)\)/{print; getline; print; exit}' "$W/w.inc" > "$W/hook.inc"
	[ -s "$W/hook.inc" ] || { echo "$n: the bank worker does not ask for the anti-flicker words again"; return 1; }
	${CC:-cc} -O1 -Wall -no-pie -fno-pie -Wno-pointer-to-int-cast -Wno-int-to-pointer-cast -I"$W" -o "$W/t" "$W/t.c" 2> "$W/cc.log" || { cat "$W/cc.log"; return 1; }
	timeout 10 "$W/t" || { echo "$n: host run failed"; return 1; }
	fn "$1" 'int64_t tisp_init(' > "$W/i.inc"
	awk '/tiziano_load_parameters\(channel/{l=1} l && /if \(READ_ONCE\(t41_vae_antiflick_user\)\)/{getline; if (/WRITE_ONCE\(t41_vae_antiflick_pending, 1\);/) ok=1} END{exit !ok}' "$W/i.inc" ||
		{ echo "$n: tisp_init does not put the request on the fresh bank"; return 1; }
	fn "$1" 'void tisp_disable_tuning(' | grep -q 'WRITE_ONCE(t41_vae_antiflick_user, 0);' || { echo "$n: the request outlives the last close"; return 1; }
}
run "$f" || exit 1
echo "$n: ok"
[ $mut = 1 ] || exit 0
k=0
for m in 's/^		if (READ_ONCE(t41_vae_antiflick_user))$/		if (0)/' 's/^    if (READ_ONCE(t41_vae_antiflick_user))	.*/    if (0)/' \
	's/^		WRITE_ONCE(t41_vae_antiflick_user, 0);$//' 's/p = READ_ONCE(t41_vae_antiflick_user);/p = 0;/' \
	's/ ? READ_ONCE(t41_vae_antiflick_user) : 0;/ ? 0 : 0;/' 's/^        WRITE_ONCE(t41_vae_antiflick_pending, 1);$//' \
	's/|| !xchg(&t41_vae_antiflick_pending, 0))/|| 0)/' 's/^	if (p & BIT(31))$/	if (p \& 3)/'; do
	sed "$m" "$f" > "$W/m.c"
	cmp -s "$W/m.c" "$f" && { echo "$n: mutant did not apply: $m"; exit 1; }
	run "$W/m.c" >/dev/null 2>&1 && { echo "$n: mutant survived: $m"; exit 1; }
	k=$((k + 1))
done
echo "$n: $k mutants killed"
