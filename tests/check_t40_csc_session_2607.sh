#!/bin/sh
# check_t40_csc_session_2607.sh [--mutate] [source]   (openimp #2607)
# Host run of the T40 CSC setter / getter with the BCSH gamut: a set stays for the session (day / night builds the block again),
# tisp_main_init of the next session starts with BT.709 full (stock tisp_set_csc_version(0, 2), 0x1e6e0) in block and getter.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
f=${1:-$(dirname "$0")/../driver/t40/tx_isp_t40_recovered.c}; n=check_t40_csc_session_2607
[ -f "$f" ] || { echo "$n: $f missing" >&2; exit 2; }
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
fn() { awk -v h="$2" 'index($0, h) == 1 && !/;$/ {p=1} p{print} p&&/^}/{exit}' "$1"; }
run() {	# $1 = source
	{
		cat <<'C'
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#define EINVAL 22
#define ENODEV 19
#define T40C2
#define READ_ONCE(x) (x)
#define WRITE_ONCE(x, v) ((x) = (v))
#define mutex_lock(l) (++*(l))
#define mutex_unlock(l) (--*(l))
#define isp_printf(...) ((void)0)
static int t40_csc_attr_lock, regtrace_t40_running_mode_lock, bad;
static uint8_t t40_csc_state[2][92]; static uint32_t tparamsN[2] = { 1 }, regtrace_bcsh_mode = 2, block;
static bool regtrace_enable_bcsh = true; static struct { bool ready; } t40_bcsh;
static void t40_bcsh_set_csc(uint32_t m) { block = m; }
static int t40_bcsh_init(uint32_t m) { block = m; t40_bcsh.ready = true; return 0; }
static int tisp_set_csc_version(uint32_t v, uint32_t s) { memset(t40_csc_state[v], 0, 92); *(uint32_t *)t40_csc_state[v] = s; return 0; }
static void t40_csc_write_user(uint32_t v, const uint8_t *b) { (void)v; (void)b; }
C
		grep '^static int32_t t40_csc_user' "$1"
		for x in 'static uint32_t t40_csc_bcsh_mode(' 'static int t40_csc_bcsh_apply(' 'static int t40_csc_attr_set(' \
			'static void t40_csc_session_start(' 'static int t40_csc_attr_get('; do fn "$1" "$x"; done
		echo 'static void block_init(void) { int bcsh_ret;'
		fn "$1" 'static int regtrace_isp_block_init_once(' | grep 't40_bcsh_init(' | sed 's/int bcsh_ret/bcsh_ret/'
		echo '(void)bcsh_ret; }'
		echo 'static void day_night(void) {'
		grep '^            t40_bcsh_init(.*));$' "$1" | sed 's/));$/);/'
		echo '}'
		echo 'static void main_init(void) { static const unsigned regtrace_tisp_main_init_csc_version_value = 2;'
		fn "$1" 'int64_t tisp_main_init(' | awk '/t40_csc_session_start\(/{print} /regtrace_isp_block_init_sync\(/{print "block_init();"; exit}'
		echo '} static void last_close(void) { static const unsigned regtrace_tisp_main_init_csc_version_value = 2;'
		fn "$1" 'static void t40_session_end(' | grep '^    t40_csc_session_start('
		cat <<'C'
}
static void is(int line, uint32_t want)
{
	uint32_t a[23];
	t40_csc_attr_get(0, (uint8_t *)a);
	if (block != want || a[0] != want) { printf("line %d: block %u getter %u want %u\n", line, block, a[0], want); bad = 1; }
}
#define IS(w) is(__LINE__, w)
static void set(uint32_t m) { uint32_t a[23] = { m }; if (t40_csc_attr_set(0, (const uint8_t *)a)) bad = 1; }
int main(void)
{
	uint32_t m;

	main_init(); IS(2);
	for (m = 0; m <= 4; m++) {
		set(m); IS(m); day_night(); IS(m);	/* the set stays in its session */
		if (m & 1) {	/* the library reads the gamut for the stream header before the first stream-on (GET before main_init) */
			uint32_t a[23];

			last_close(); t40_csc_attr_get(0, (uint8_t *)a);
			if (a[0] != 2) { printf("after the last close of a session with gamut %u: getter %u want 2\n", m, a[0]); bad = 1; }
		}
		main_init(); IS(2); day_night(); IS(2);	/* and ends with it */
	}
	regtrace_bcsh_mode = 0; main_init(); if (block != 0) { puts("module parameter bcsh_mode lost"); bad = 1; }
	if (t40_csc_attr_lock || regtrace_t40_running_mode_lock) bad = 1;
	return bad;
}
C
	} > "$W/t.c"
	${CC:-cc} -O1 -w -o "$W/t" "$W/t.c" 2> "$W/cc.log" || { head -3 "$W/cc.log"; return 1; }
	timeout 10 "$W/t"
}
run "$f" || { echo "$n: FAIL"; exit 1; }
[ $mut = 1 ] || { echo "$n: ok"; exit 0; }
k=0
for m in '/^static void t40_session_end(/,/^}/s/^    t40_csc_session_start(.*//' '/^int64_t tisp_main_init(/,/^}/s/^    t40_csc_session_start(.*//' 's/^    WRITE_ONCE(t40_csc_user, -1);//' 's/^    \*(uint32_t \*)t40_csc_state\[0\] = standard;//' \
	's/bcsh_ret = t40_bcsh_init(t40_csc_bcsh_mode())/bcsh_ret = t40_bcsh_init(regtrace_bcsh_mode)/;s/^    WRITE_ONCE(t40_csc_user, (int32_t)/    regtrace_bcsh_mode = (/' \
	's/^            t40_bcsh_init(t40_csc_bcsh_mode()));/            t40_bcsh_init(regtrace_bcsh_mode));/' \
	's/^    return user >= 0 ? (uint32_t)user : regtrace_bcsh_mode;/    return user >= 0 ? (uint32_t)user : 2;/' 's/^    t40_bcsh_set_csc(gamut);//'; do
	k=$((k + 1)); sed "$m" "$f" > "$W/m.c"
	cmp -s "$f" "$W/m.c" && { echo "$n: mutant $k did not apply"; exit 1; }
	run "$W/m.c" > /dev/null 2>&1 && { echo "$n: mutant $k survived"; exit 1; }
done
echo "$n: ok ($k mutants die)"
