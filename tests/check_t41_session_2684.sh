#!/bin/sh
# check_t41_session_2684.sh [driver] [--mutate]   (openimp #2684, #2685)
# #2684: the T41 input (CSI, VIC, sensor) starts once per session, at the video stream-on, like stock. Before, the start of
#        the first output ran it again from the second session on and reset the CSI receiver under the running sensor.
# #2685: a close of /dev/framechanN leaves channel state 1 alone (tx-isp was closed first); before, it wrote 2 and tx-isp
#        could not be opened again. State 3 goes to 2 (beyond the vendor: our open refuses 3).
# Host run of the driver functions; oracle against the vendor module (T41_OEM_KO + T41_NOINL_O, python3 unicorn /
# pyelftools; else SKIP): tools/ko_emu/oracle_t41_session_2684.py.
d=${1:-$(dirname "$0")/../driver}; t=$(cd "$(dirname "$0")" && pwd); n=check_t41_session_2684; f=$d/t41/tx_isp_t41_recovered.c
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
if [ "$2" = --mutate ]; then
	SESSION_NO_ORACLE=1 sh "$0" "$d" >/dev/null 2>&1 || { echo "$n: unmutated source fails"; exit 1; }
	c=0; mkdir "$w/t41"
	while read -r m; do
		c=$((c + 1)); sed "$m" "$f" > "$w/t41/tx_isp_t41_recovered.c"
		cmp -s "$f" "$w/t41/tx_isp_t41_recovered.c" && { echo "$n: mutant $c does not apply"; exit 1; }
		SESSION_NO_ORACLE=1 sh "$0" "$w" >/dev/null 2>&1 && { echo "$n: mutant $c not caught"; exit 1; }
	done <<'M'
s/^static int t41_defer_csi_start;/static int t41_defer_csi_start = 1;/
s/^static int t41_defer_sensor_start;/static int t41_defer_sensor_start = 1;/
s/^        ret = t41_input_start_late();/        ret = t41_video_s_stream_late();/
s/^	    t41_defer_sensor_start <= 0)$/	    t41_defer_sensor_start < 0)/
s/^	if (\*(u32 \*)((char \*)channel + 0x2f4) >= 3)$//
s/^	if (\*(u32 \*)((char \*)channel + 0x2f4) >= 3)$/	if (*(u32 *)((char *)channel + 0x2f4) >= 4)/
M
	echo "$n: $c mutants caught"; exit 0
fi
fail() { echo "$n: $1"; exit 1; }
fn() { awk -v s="$1" 'index($0, s) == 1 && !/;$/{on=1} on{print} on&&/^}/{exit}' "$f"; }
fn 'static int t41_input_start_late(' > "$w/late"; fn 'int tx_isp_t41_frame_channel_release(' > "$w/rel"
[ -s "$w/late" ] || fail "no t41_input_start_late: the start of an output runs the whole input start again"
[ -s "$w/rel" ] || fail "tx_isp_t41_frame_channel_release not found"
for x in 'int32_t ispcore_frame_channel_streamon(' 'static int t41_bypass_input_start('; do
	fn "$x" > "$w/fn"
	grep -q 't41_input_start_late()' "$w/fn" && ! grep -q 't41_video_s_stream_late()' "$w/fn" || fail "$x...) starts the input itself"
done
{
	printf '%s\n' '#include <stdio.h>' '#include <string.h>' '#include <errno.h>' 'typedef unsigned int u32;' 'struct mutex { int x; };'
	grep -E '^static (unsigned )?int t41_(defer_(vic_irq|vic_start|isp_start|sensor_start|csi_start)|late_start_mask)( = [-0-9]+)?;' "$f"
	cat <<'C'
static int late, off;
static int t41_video_s_stream_late(void) { late++; return 0; }
static int t41_kernel_data_ptr(const void *p) { return p != NULL; }
static void t41_heapwatch_mark(const char *s) { (void)s; }
static void private_mutex_lock(struct mutex *m) { (void)m; }
static void private_mutex_unlock(struct mutex *m) { (void)m; }
static int tx_isp_t41_frame_channel_streamoff(void *c) { off++; *(u32 *)((char *)c + 0x2f4) = 3; return 0; }
static void __vb2_queue_free(void *q, void *n) { (void)q; (void)n; }
C
	cat "$w/late" "$w/rel"
	cat <<'C'
int main(void)
{
	static const u32 want[5] = { 0, 1, 2, 2, 2 };
	static long long mem[0x400 / 8];
	char *c = (char *)mem;
	u32 s;
	int bad = 0;

	t41_input_start_late();
	if (late) { printf("input: started again by an output\n"); bad = 1; }
	t41_defer_sensor_start = 1;	/* bring-up build: a producer held back starts, once */
	t41_input_start_late();
	t41_input_start_late();
	if (late != 1) { printf("input: the late start of a held back producer ran %d times\n", late); bad = 1; }
	for (s = 1; s <= 4; s++) {
		*(u32 *)(c + 0x2f4) = s; off = 0;
		tx_isp_t41_frame_channel_release(c);
		if (*(u32 *)(c + 0x2f4) != want[s] || off != (s == 4)) { printf("close: state %u -> %u, want %u\n", s, *(u32 *)(c + 0x2f4), want[s]); bad = 1; }
	}
	return bad;
}
C
} > "$w/t.c"
[ "$(grep -cE '^static (unsigned )?int t41_(defer|late)' "$w/t.c")" = 6 ] || fail "bring-up switches not found"
${HOSTCC:-cc} -O1 -w -o "$w/t" "$w/t.c" || fail "host build"
out=$("$w/t") || fail "$out"
PY=${T41_UC_PY:-python3}
if [ -n "${SESSION_NO_ORACLE:-}" ] || [ ! -r "${T41_NOINL_O:-}" ] || [ ! -r "${T41_OEM_KO:-}" ] || ! "$PY" -c "import unicorn, elftools" 2>/dev/null; then
	echo "$n: host run ok, oracle SKIP (T41_OEM_KO / T41_NOINL_O / python3 unicorn+pyelftools)"; exit 0
fi
out=$("$PY" "$t/../tools/ko_emu/oracle_t41_session_2684.py" "$T41_OEM_KO" "$T41_NOINL_O" 2>&1 | tail -4)
echo "$out" | grep -q 'vendor run, 0 of 3 parts differ$' || fail "$out"
echo "$n: OK ($out)"
