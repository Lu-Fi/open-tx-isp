#!/bin/sh
# t40_pipe_park_1207_host.sh [driver/t40]   (Lu-Fi/openimp#1207)
# Host test of the T40 frame-channel pipeline park (vendor-equal stream off/on inside one session).
# Extracts regtrace_t40_pipe_park_ref / _unpark_ref / _session_end from the driver, links them against
# refcount models of the core IRQ / VIC / CSI stream helpers (same "first on starts, last off stops"
# rule as the driver) and checks: an all-channels-off phase does not stop the pipeline, the next
# stream on of any channel does not restart it, the session end stops it exactly once, t40_pipe_park=0
# keeps the old behaviour.  Static part: the hooks sit where the vendor flow needs them.
d=${1:-$(dirname "$0")/../driver/t40}
f=$d/tx_isp_t40_recovered.c
[ -f "$f" ] || { echo "usage: $0 [driver/t40]" >&2; exit 2; }
fail=0
ext() { awk -v n="$1" '$0 ~ "^static void "n"\\(" && $0 !~ /;$/ {on=1} on{print} on&&/^}/{exit}' "$f"; }
t=$(mktemp -d) || exit 2
trap 'rm -rf "$t"' EXIT
{ ext regtrace_t40_pipe_park_ref; ext regtrace_t40_pipe_unpark_ref; ext regtrace_t40_pipe_session_end; } > "$t/fns.c"
awk '/^static int regtrace_core_event_stream_excl\(/{on=1} on{print} on&&/^}/{exit}' "$f" > "$t/excl.c"
[ "$(grep -c '^static void regtrace_t40_pipe_' "$t/fns.c")" = 3 ] || { echo "t40_pipe_park_1207: park functions not found"; exit 1; }
cat > "$t/main.c" <<'EOC'
#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#define KERN_INFO ""
#define printk printf
typedef unsigned int uint;
static int regtrace_core_irq_stream_refcnt[2], regtrace_vinum_vic_refcnt[2], regtrace_vinum_csi_refcnt[2];
static int hw_on[3], hw_starts[3], hw_stops[3];
static int regtrace_channel_vinum(int ch) { return ch < 3 ? 0 : 1; }
static int keep_off;
static void t40_ae_keep_off(void) { keep_off++; }	/* openimp #2591: the sensor of vinum 0 stops */
static int regtrace_fr_mark(uint32_t id, uint32_t aux) { (void)id; (void)aux; return 0; }
static int model(int k, int *rc, int ch, int en)
{
    int v = regtrace_channel_vinum(ch);
    if (en) { if (rc[v]++ > 0) return 0; hw_on[k] = 1; hw_starts[k]++; return 0; }
    if (rc[v] > 1) { rc[v]--; return 0; }
    rc[v] = 0; if (hw_on[k]) { hw_on[k] = 0; hw_stops[k]++; } return 0;
}
static int regtrace_core_irq_stream(int ch, int en) { return model(0, regtrace_core_irq_stream_refcnt, ch, en); }
static long regtrace_framechan_call_vic_stream(int ch, int en) { return model(1, regtrace_vinum_vic_refcnt, ch, en); }
static long regtrace_framechan_call_csi_stream(int ch, int en) { return model(2, regtrace_vinum_csi_refcnt, ch, en); }
static int regtrace_core_first_frame_regs(int en) { (void)en; return 0; }
static bool regtrace_t40_pipe_park = true;
static bool regtrace_t40_pipe_parked[2];
static bool regtrace_t40_tisp_booted;
static int regtrace_sensor_core_initialized;    /* #1818 */
static uint regtrace_t40_pipe_park_count, regtrace_t40_pipe_unpark_count;
#include "fns.c"
/* the stream event: on = enable helpers then unpark; off = park then disable helpers (driver order) */
static void on(int ch) { regtrace_core_irq_stream(ch, 1); regtrace_framechan_call_csi_stream(ch, 1); regtrace_framechan_call_vic_stream(ch, 1); regtrace_t40_pipe_unpark_ref(ch); }
static void off(int ch) { regtrace_t40_pipe_park_ref(ch); regtrace_core_irq_stream(ch, 0); regtrace_framechan_call_vic_stream(ch, 0); regtrace_framechan_call_csi_stream(ch, 0); }
/* #2122: a STREAMON whose VIC stage fails: the driver runs the other stages, so all references are taken */
#include <errno.h>
#define ENOIOCTLCMD 515
static int fail_ret;
static void t40_pipe_lock(void) { }
static void t40_pipe_unlock(void) { }
static int regtrace_core_event_stream(void *pad, int en)
{
    int ch = (int)(intptr_t)pad;
    if (en) { on(ch); regtrace_t40_tisp_booted = true; return fail_ret; }
    off(ch); return 0;
}
static bool have_sensor = true;
static bool t40_sensor_attr_bound(void) { return have_sensor; }
#include "excl.c"
static int bad;
static void expect(const char *what, int ok) { if (!ok) { printf("FAIL %s\n", what); bad++; } }
static int all(int v) { return hw_on[0] == v && hw_on[1] == v && hw_on[2] == v; }
static int starts(int n) { return hw_starts[0] == n && hw_starts[1] == n && hw_starts[2] == n; }
static int stops(int n) { return hw_stops[0] == n && hw_stops[1] == n && hw_stops[2] == n; }
int main(void)
{
    int i;
    regtrace_t40_tisp_booted = true;
    on(0); on(1); expect("start", all(1) && starts(1));
    off(0); on(0); expect("ch0 edge while ch1 streams", all(1) && starts(1) && stops(0));
    for (i = 0; i < 50; i++) {
        off(0); off(1);
        expect("all channels off keeps the pipeline (vendor)", all(1) && stops(0) && regtrace_t40_pipe_parked[0]);
        if (i & 1) { on(1); on(0); } else { on(0); on(1); }
        expect("re-enable takes the parked pipeline over", all(1) && starts(1) && !regtrace_t40_pipe_parked[0]);
        expect("refcounts = streaming channels", regtrace_vinum_vic_refcnt[0] == 2 && regtrace_vinum_csi_refcnt[0] == 2 && regtrace_core_irq_stream_refcnt[0] == 2);
    }
    off(1); off(0);
    regtrace_t40_pipe_session_end();
    expect("session end stops the parked pipeline once", all(0) && stops(1) && regtrace_vinum_vic_refcnt[0] == 0 && regtrace_vinum_csi_refcnt[0] == 0 && regtrace_core_irq_stream_refcnt[0] == 0);
    expect("session end clears the boot flag", !regtrace_t40_tisp_booted);
    expect("the AE pause starts when the parked sensor stops", keep_off == 1);
    regtrace_t40_pipe_session_end();
    expect("second session end is a no-op", stops(1) && keep_off == 1);
    on(0); expect("next session starts fresh", all(1) && starts(2));
    off(0); regtrace_t40_pipe_session_end();
    regtrace_t40_pipe_park = false;
    on(0); off(0);
    expect("t40_pipe_park=0: last channel off stops the pipeline (old behaviour)", all(0) && stops(3) && !regtrace_t40_pipe_parked[0]);
    regtrace_t40_pipe_park = true;
#define CNT(n) (regtrace_vinum_vic_refcnt[0] == (n) && regtrace_vinum_csi_refcnt[0] == (n) && regtrace_core_irq_stream_refcnt[0] == (n))
    fail_ret = -EIO;
    expect("a failed first start returns its error", regtrace_core_event_stream_excl((void *)0, 1) == -EIO);
    expect("a failed first start leaves nothing running or parked", all(0) && CNT(0) && !regtrace_t40_pipe_parked[0] && !regtrace_t40_tisp_booted);
    fail_ret = 0;
    expect("the next start works", regtrace_core_event_stream_excl((void *)1, 1) == 0 && all(1) && CNT(1));
    fail_ret = -EIO;
    expect("a failed second start leaves the running channel alone", regtrace_core_event_stream_excl((void *)0, 1) == -EIO && all(1) && CNT(1) &&
           regtrace_t40_tisp_booted && !regtrace_t40_pipe_parked[0]);
    fail_ret = 0; have_sensor = false;
    expect("no sensor, no start, and the running channel keeps its references", regtrace_core_event_stream_excl((void *)0, 1) == -EINVAL && all(1) && CNT(1));
    have_sensor = true;
    fail_ret = -ENOIOCTLCMD;
    expect("no handler counts as started", regtrace_core_event_stream_excl((void *)0, 1) == -ENOIOCTLCMD && CNT(2));
    printf("t40_pipe_park_1207: %s (park %u unpark %u)\n", bad ? "FAIL" : "OK", regtrace_t40_pipe_park_count, regtrace_t40_pipe_unpark_count);
    return bad != 0;
}
EOC
${CC:-cc} -O1 -Wall -Wextra -Werror -Wno-unused-function -I"$t" "$t/main.c" -o "$t/t" && "$t/t" || fail=1
# static part: hook placement
blk=$(awk '/^static int regtrace_core_event_stream\(void \*pad_arg, int enable\)/{on=1} on{print} on&&/^}/{exit}' "$f")
echo "$blk" | grep -q 'regtrace_t40_tisp_booted) {' || { echo "t40_pipe_park_1207: bootstrap not gated by the boot flag"; fail=1; }
# park_ref is the first statement of the stream-off branch and runs before every refcounted stop of that branch (core IRQ,
# VIC, CSI): it takes the extra references that keep the pipeline up. #1729 moved the IRQ stop behind the VIC stop
# (vendor ispcore_video_s_stream order), so the IRQ stop is no longer the line after park_ref.
echo "$blk" | awk '/regtrace_t40_pipe_park_ref\(channel\);/{p=NR; n++; if (prev !~ /} else {/) e=1}
	/regtrace_core_irq_stream\(channel, 0\);/{i++; if(!p)e=1} /regtrace_framechan_call_vic_stream\(channel, 0\);/{v++; if(!p)e=1}
	/regtrace_framechan_call_csi_stream\(channel, 0\);/{c++; if(!p)e=1} {prev=$0} END{exit e||n!=1||i!=1||v!=1||c!=1}' || { echo "t40_pipe_park_1207: park_ref must be the first step of the stream-off teardown, before the IRQ / VIC / CSI stops"; fail=1; }
echo "$blk" | grep -q 'regtrace_t40_pipe_unpark_ref(channel);' || { echo "t40_pipe_park_1207: unpark missing in stream on"; fail=1; }
rel=$(awk '/^static int regtrace_tx_isp_release\(/{on=1} on{print} on&&/^}/{exit}' "$f")
echo "$rel" | awk '/regtrace_t40_pipe_session_end\(\);/{p=NR} /regtrace_t40_core_slake_reset\(\);/{s=NR} END{exit !(p&&s&&p<s)}' || { echo "t40_pipe_park_1207: session end must stop the parked pipeline before the core slake reset"; fail=1; }
grep -q '^static bool regtrace_t40_pipe_park = true;' "$f" || { echo "t40_pipe_park_1207: t40_pipe_park must default to 1"; fail=1; }
exit $fail
