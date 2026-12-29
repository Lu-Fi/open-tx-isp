#!/bin/sh
# t23_fs_prime_2547_host.sh [--mutate] [driver/t23 dir]   (Lu-Fi/openimp #2547)
# T23 fast_start=1: the kernel primes frame channel 0, the first user setup of the channel is ignored (vendor
# zeratul_ignore_first_time).  A first client with another picture or buffer count must get its own queue (it got
# QBUF -EINVAL), a client that fits the prime must keep the running one.  Host model around the real driver text
# (open / set_fmt / reqbufs / qbuf / streamon / release and the fast-start glue) on a fake ISP pad.
# #2548: fs_chn0_paddr keeps the refused range until the output has left it (first finished frame elsewhere, seen by
# the channel 0 part of the core interrupt before the frame is handed out), then reads 0.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t23}; c=$d/tx_isp_t23_core.c; i=$d/tx_isp_t23_fast_start.inc
CC=${HOSTCC:-cc}
command -v "$CC" >/dev/null 2>&1 || { echo "t23_fs_prime_2547_host: SKIP (no cc)"; exit 0; }
[ -r "$c" ] && [ -r "$i" ] || { echo "usage: $0 [--mutate] [driver/t23 dir]" >&2; exit 2; }
t=$(mktemp -d) || exit 2; trap 'rm -rf "$t"' EXIT
blk() { # file, first line (prefix): the block up to its closing brace; prototypes are skipped
	awk -v f="$2" 'index($0, f) == 1 && !p {b=""; q=1} q{b=b $0 "\n"} q&&/;$/&&!/{/{q=0} q&&/{$/{p=1; q=0; printf "%s", b; next} p{print} p&&/^}/{exit}' "$1"
}
gen() { # core, inc
	sed -n '/^#define FC32(c, o)/,/^#define FC_BAD(p)/p' "$1"
	blk "$2" 'noinline int zbuffer_user_mask(int chn)'
	blk "$2" 'noinline int zeratul_ignore_first_time('
	blk "$2" 'static int t23_fs_ignore('
	for f in 'struct t23_vb2_list {' 'struct t23_vb2_queue_view {' 'struct t23_vb2_buffer_view {' 'struct t23_vb2_streamoff_channel {' \
		'enum t23_module_state {' 'struct t23_frame_image_format {' 'struct t23_frame_channel_abi {' \
		'struct t23_vfc_reqbufs_channel {' 'struct t23_vfc_reqbufs_buffer {' \
		'int32_t __enqueue_in_driver(' 'void __vb2_queue_cancel(' 'int32_t __frame_channel_vb2_streamoff(' ; do
		blk "$1" "$f" | sed 's/^\tvoid \*pad;/\tu32 pad;/'
	done
	grep '^#define T23_VBQ_' "$1"
	for f in 'int32_t __vb2_queue_free(' 'static int32_t frame_channel_release(' 'static int frame_channel_open(' \
		'static int32_t frame_channel_vidioc_set_fmt(' 'static __always_inline void t23_vfc_queued_add_tail(' \
		'static __always_inline long t23_vfc_reqbufs(' 'static __always_inline long t23_vfc_qbuf(' 'static __always_inline long t23_vfc_streamon('; do
		blk "$1" "$f"
	done
	grep -q '^static void t23_fs_ch0_frame(uint32_t y, uint32_t uv)$' "$2" ||
		echo 'static void t23_fs_ch0_frame(uint32_t y, uint32_t uv) { (void)y; (void)uv; }'
	for f in 'static void t23_fs_ch0_frame(' 'static int t23_fs_first(' 'static int t23_fs_fmt_fits(' 'static int t23_fs_drop(' \
		'static int t23_fs_check_fmt(' 'static int t23_fs_check_count('; do blk "$2" "$f"; done
	# the channel 0 part of the core interrupt, on a model of the done FIFO
	echo 'static void isr_ch0(uintptr_t sd, uintptr_t fsd) { uint32_t ev[7] = { 0 }, uv, n; uintptr_t r;'
	awk '/^int32_t ispcore_interrupt_service_routine\(uintptr_t sd\)$/{p=1} p&&/0xd13c/{q=1} q{print} q&&/^\t\t}$/{exit}' "$1" |
		sed 's/FC32(r, /HWR(/g; s/ISR_REGS(sd)/0/g'
	echo '}'
}
cat > "$t/head.c" <<'M'
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stddef.h>
#include <ucontext.h>
typedef uint8_t u8; typedef uint32_t u32;
#define EINVAL 22
#define ENOMEM 12
#define EBUSY 16
#define ENOIOCTLCMD 515
#define __user
#define noinline __attribute__((noinline))
#undef __always_inline
#define __always_inline inline
#define BUILD_BUG_ON(x) _Static_assert(!(x), #x)
#define KERN_NOTICE ""
#define printk(...) ((void)0)
#define isp_printf(l, ...) ((void)0)
#define KERNEL_DS 1
#define FC32X(c, o) (*(uint32_t *)((char *)(c) + (o)))
typedef int mm_segment_t; typedef int spinlock_t; typedef int wait_queue_head_t;
enum dma_data_direction { DMA_X };
struct inode; struct completion { int d; };
struct mutex { int held; };
struct file { void *private_data; };
static struct mutex t23_fs_lock;
static int seg, badcopy;
static int get_fs(void) { return seg; }
static void set_fs(int s) { seg = s; }
static void mutex_lock(struct mutex *m) { if (m->held++) { puts("double lock"); exit(9); } }
static void mutex_unlock(struct mutex *m) { m->held--; }
#define private_mutex_lock(m) ((void)(m))
#define private_mutex_unlock(m) ((void)(m))
#define __private_spin_lock_irqsave(l, f) ((void)(l), (void)(f))
#define private_spin_unlock_irqrestore(l, f) ((void)(l), (void)(f))
#define private_wake_up_all(q) ((void)(q))
#define private_init_completion(q) ((void)(q))
#define private_msleep(n) ((void)0)
#define private_dma_sync_single_for_device(...) ((void)0)
#define tx_isp_qbuf_phys_check(a, l) 0
#define tx_isp_qbuf_reject(...) 0
#define regtrace_t23_qbuf_guard 0
#define t23_jr_wait_stop "%u%u"
#define t23_jr_streamoff_stop ""
/* user copies: a kernel address (not from the client's area) needs KERNEL_DS */
static uint32_t uarea[256];
static int usr(const void *p) { return ((const uint32_t *)p >= uarea && (const uint32_t *)p < uarea + 256) || seg; }
static unsigned long private_copy_from_user(void *d, const void *s, size_t n) { if (!usr(s)) { badcopy++; return n; } memcpy(d, s, n); return 0; }
static unsigned long private_copy_to_user(void *d, const void *s, size_t n) { if (!usr(d)) { badcopy++; return n; } memcpy(d, s, n); return 0; }
static char arena[1 << 16] __attribute__((aligned(16))); static size_t used; static int live;
static void *private_kmalloc(size_t n, int f) { void *p = arena + used; (void)f; used += (n + 15) & ~15ul; live++; return p; }
static void private_kfree(void *p) { if (!p) { puts("free of nothing"); exit(9); } live--; }
static int t23_ivdc_direct_mode, isp_ch0_pre_dequeue_time, g_banks; static uint32_t g_banks_sum[1];
static int frame_channel_width = 1280, frame_channel_height = 720, frame_channel_nrvbs = 2;
int frame_channel1_width, frame_channel1_height, frame_channel1_nrvbs;
int frame_channel2_width, frame_channel2_height, frame_channel2_nrvbs, fs1_zbuffer_type, fs2_zbuffer_type;
static unsigned regtrace_t23_source_sensor_width = 1280, regtrace_t23_source_sensor_height = 720;
static int t23_fs_primed, t23_fs_kmode, t23_fs_cnt[6][3], t23_fs_ch0_open;
static uint32_t t23_fs_chn0_paddr, t23_fs_refused_end;
#define T23_ISR_FIFO_MAX 64
static struct file t23_fs_kf_ch0;
static void t23_fs_wait_prime(struct file *f) { (void)f; }
static void __fill_v4l2_buffer(void *s, void *d) { (void)s; (void)d; }
/* the ISP side of the pad */
static struct { int on, starts, stops, fmts; uint32_t fmt[28], addr[16]; int n; } hw;
static struct { uint32_t y[8], uv[8]; int n, rd; } done;	/* the UV read pops the entry */
static uint32_t dummy_reg, at_frame, got_y; static int frames;
static uint32_t *hwr(uint32_t o)
{
	static uint32_t v;
	switch (o) {
	case 0xd13c: v = done.rd == done.n; break;
	case 0xd158: v = done.uv[done.rd++]; break;
	case 0xd138: v = done.y[done.rd - 1]; break;
	default: return &dummy_reg;
	}
	return &v;
}
#define HWR(o) (*hwr(o))
static int tx_isp_send_event_to_remote(void *pad, uint32_t ev, void *p)
{
	uint32_t *f = p;
	(void)pad;
	switch (ev) {
	case 0x3000002: if (hw.on) { puts("format change under a running stream"); exit(9); }
		f[5] = f[1]; f[6] = f[1] * ((f[2] + 15) & ~15u) * 3 / 2; memcpy(hw.fmt, f, 0x70); hw.fmts++; break;
	case 0x3000003: hw.on = 1; hw.starts++; break;
	case 0x3000004: hw.on = 0; hw.n = 0; hw.stops++; break;
	case 0x3000006: frames++; got_y = f[2]; at_frame = t23_fs_chn0_paddr; break;
	case 0x3000005: hw.addr[hw.n++ & 15] = FC32X(p, 8); break;
	}
	return 0;
}
static int t23_fs_check_fmt(uintptr_t chan, unsigned long arg) __attribute__((unused));
static int t23_fs_check_count(uintptr_t chan, unsigned long arg) __attribute__((unused));
static int32_t frame_channel_vidioc_set_fmt(uintptr_t chan, uint32_t arg);
M
cat > "$t/main.c" <<'M'
static uint32_t chan_mem[0x2ec / 4];
#define CH ((uintptr_t)chan_mem)
#define CK(c, m) do { if (!(c)) { printf("case %d: %s\n", cs, m); bad++; } } while (0)
static int cs, bad, rcv; static ucontext_t mc, tc; static char stk[1 << 16];
static struct file uf = { chan_mem };
static uint32_t *ua(void) { memset(uarea, 0, sizeof(uarea)); return uarea; }
static uint32_t *fmt(uint32_t w, uint32_t h, uint32_t sw, uint32_t sh)
{
	uint32_t *f = ua();
	f[0] = 1; f[1] = w; f[2] = h; f[3] = 0x3231564e; f[7] = 8; f[22] = 1;
	if (sw) { f[18] = 1; f[19] = sw; f[20] = sh; }
	if (w != sw && sw) { f[13] = 1; f[16] = w; f[17] = h; }
	return f;
}
static long sf(uint32_t *f) { return frame_channel_vidioc_set_fmt(CH, (uint32_t)(uintptr_t)f); }
static long req(int n) { uint32_t *r = ua(); r[0] = n; r[1] = 1; r[2] = 2; return t23_vfc_reqbufs(CH, (unsigned long)r); }
static long qb(int i, uint32_t a, uint32_t len) { uint32_t *b = ua(); b[0] = i; b[1] = 1; b[12] = 2; b[13] = a; b[14] = len; return t23_vfc_qbuf(CH, (unsigned long)b); }
static long son(void) { uint32_t *a = ua(); a[0] = 1; return t23_vfc_streamon(CH, (unsigned long)a); }
static void queue_init(void)
{
	chan_mem[0x24 / 4] = 1; chan_mem[0x34 / 4] = 0x80; chan_mem[0x3c / 4] = 2; chan_mem[0x2d0 / 4] = 2;
	chan_mem[0x210 / 4] = chan_mem[0x214 / 4] = CH + 0x210; chan_mem[0x21c / 4] = chan_mem[0x220 / 4] = CH + 0x21c;
}
#define PA 0x3000000u
#define PSZ 1382400u
static void prime(void)
{
	int i; long r;
	t23_fs_kf_ch0.private_data = chan_mem; t23_fs_kmode = 1; seg = 1;
	r = frame_channel_open(0, &t23_fs_kf_ch0); t23_fs_ch0_open = 1;
	r |= sf(fmt(1280, 720, 1280, 720)); r |= req(2);
	for (i = 0; i < 2; i++) r |= qb(i, PA + i * PSZ, PSZ);
	r |= son(); t23_fs_kmode = 0; seg = 0; t23_fs_primed = 1; t23_fs_chn0_paddr = PA;
	CK(!r && hw.on && hw.n == 2, "the model does not prime");
}
/* one library start: open, SET_FMT, REQBUFS, QBUF, STREAMON; 1 = the user's queue runs, 2 = the prime runs */
static int client(uint32_t *f, int n, uint32_t len)
{
	uint32_t a = 0x3700000u; int i; long r;
	CK(frame_channel_open(0, &uf) == 0, "open"); CK(sf(f) == 0, "SET_FMT"); CK(req(n) == 0, "REQBUFS");
	for (i = 0; i < n; i++) { r = qb(i, a + i * len, len); CK(r == 0, "QBUF -EINVAL"); }
	CK(son() == 0, "STREAMON"); CK(hw.on && chan_mem[0x2d0 / 4] == 4, "no stream");
	CK((int)chan_mem[0x20c / 4] == n && live == n, "buffer records");
	if (hw.n == n && hw.addr[0] == a) return 1;
	return hw.addr[0] == PA && hw.addr[1] == PA + PSZ && hw.n == 2 ? 2 : 0;
}
/* one finished frame: the interrupt, then what the library reads behind the frame it gets */
static uint32_t frame(uint32_t y, uint32_t uv)
{
	static uint32_t fsd[0x80 / 4];
	int n = frames;
	done.y[0] = y; done.uv[0] = uv; done.n = 1; done.rd = 0; isr_ch0(0, (uintptr_t)fsd);
	CK(frames == n + 1 && got_y == y, "frame lost"); return at_frame;
}
#define UV(w, h) ((w) * (((h) + 15u) & ~15u))
static void run(void)
{
	uint32_t *f; int r;
	memset(&hw, 0, sizeof(hw)); queue_init(); prime();
	switch (cs) {
	case 0: r = client(fmt(1280, 720, 1280, 720), 2, PSZ); CK(r == 2 && hw.stops == 0 && hw.starts == 1 && t23_fs_primed, "the fitting client lost the prime");
		/* its next start in the session is a normal one, also with another size */
		frame_channel_release(0, &uf); r = client(fmt(640, 360, 1280, 720), 2, 353280); CK(r == 1 && t23_fs_primed && t23_fs_ch0_open, "2nd start after the adopted one"); break;
	case 1: r = client(fmt(640, 360, 1280, 720), 2, 353280); CK(r == 1 && hw.stops == 1 && !t23_fs_ch0_open, "crop client");
		CK(hw.fmt[1] == 640 && hw.fmt[2] == 360 && hw.fmt[13] == 1, "crop client format");
		frame_channel_release(0, &uf); CK(!hw.on && !live, "close leaves the stream"); r = client(fmt(1280, 720, 1280, 720), 2, PSZ); CK(r == 1, "2nd client"); break;
	case 2: r = client(fmt(640, 360, 640, 360), 2, 353280); CK(r == 1, "scaled client"); break;
	case 3: r = client(fmt(1280, 720, 1280, 720), 3, PSZ); CK(r == 1 && hw.fmt[1] == 1280 && hw.fmt[19] == 1280, "3 buffers"); break;
	case 4: r = client(fmt(1280, 720, 1280, 720), 1, PSZ); CK(r == 1, "1 buffer"); break;
	case 5: r = client(fmt(1280, 720, 0, 0), 2, PSZ); CK(r == 2, "scaler off at the sensor size lost the prime"); break;
	case 6: f = fmt(1280, 720, 1280, 720); f[13] = 1; f[16] = 1280; f[17] = 720; r = client(f, 2, PSZ); CK(r == 2, "full crop lost the prime"); break;
	case 7: f = fmt(1280, 720, 1280, 720); f[23] = 1; f[26] = 640; f[27] = 360; r = client(f, 2, PSZ); CK(r == 1, "front crop"); break;
	case 8: regtrace_t23_source_sensor_width = 1920; r = client(fmt(1280, 720, 0, 0), 2, PSZ); CK(r == 1, "scaler off, other sensor size"); break;
	case 9: f = fmt(1280, 720, 1280, 720); f[13] = 1; f[14] = 8; f[16] = 1280; f[17] = 720; r = client(f, 2, PSZ); CK(r == 1, "shifted crop"); break;
	case 10: f = fmt(1280, 720, 1408, 792); r = client(f, 2, PSZ); CK(r == 1, "crop of a larger scaler picture"); break;
	case 11: frame_channel_open(0, &uf); frame_channel_release(0, &uf);	/* a probe: open + close */
		r = client(fmt(1280, 720, 1280, 720), 2, PSZ); CK(r == 1, "client after an open + close"); break;
	case 12: r = client(fmt(1264, 720, 0, 0), 2, 1264 * 720 * 3 / 2); CK(r == 1, "narrower buffer without a crop"); break;
	case 13: CK(t23_fs_first(1, CH) == 1, "the first setup is not seen");
		chan_mem[0x2c0 / 4] = 1; CK(!t23_fs_first(1, CH), "channel 1 taken for the primed one"); break;
	case 14: /* refused format: the range is the ISP's until a frame ends in the user's buffer */
		CK(frame(PA, PA + UV(1280, 720)) == PA && frame(PA + PSZ, PA + PSZ + UV(1280, 720)) == PA, "value lost while primed");
		r = client(fmt(640, 360, 1280, 720), 2, 353280); CK(r == 1 && t23_fs_chn0_paddr == PA, "value gone at the drop");
		CK(frame(PA, PA + UV(1280, 720)) == PA && frame(PA + PSZ, PA + PSZ + UV(1280, 720)) == PA, "first / last prime buffer taken for free");
		CK(frame(0, 0) == PA, "an empty FIFO word taken for a frame");
		CK(frame(0x3700000u, PA + PSZ) == PA, "UV still in the prime");
		CK(frame(PA, 0x3700000u) == PA, "Y still in the prime");
		CK(frame(0x3700000u, 0x3700000u + UV(640, 360)) == 0, "value kept, or cleared after the frame was handed out");
		CK(frame(PA, PA + UV(1280, 720)) == 0 && frame(0x3700000u + 353280u, 0x3800000u) == 0, "value came back"); break;
	case 15: /* refused count: same; the frame right behind the last primed byte is not the prime's */
		r = client(fmt(1280, 720, 1280, 720), 3, PSZ); CK(r == 1 && t23_fs_chn0_paddr == PA, "count: value gone at the drop");
		CK(frame(PA + 2 * PSZ - 8, PA + 2 * PSZ - 8) == PA, "count: end of the prime"); CK(frame(PA + 2 * PSZ, PA + 3 * PSZ) == 0, "count: value kept"); break;
	case 16: /* adopted prime: the value stays, whatever finishes */
		r = client(fmt(1280, 720, 1280, 720), 2, PSZ); CK(r == 2, "adopt"); frame(PA, PA + UV(1280, 720));
		CK(frame(0x3700000u, 0x3800000u) == PA, "value of an adopted prime cleared"); break;
	case 17: /* height not a multiple of 16: the range has the aligned one */
		frame_channel_height = 360; frame_channel_width = 640; r = client(fmt(1280, 720, 1280, 720), 2, PSZ); CK(r == 1, "360 line prime");
		CK(frame(PA + 2 * 353280u - 8, PA + 2 * 353280u - 8) == PA, "aligned height"); CK(frame(0x3700000u, 0x3800000u) == 0, "360: value kept"); break;
	}
	CK(!badcopy, "kernel copy without KERNEL_DS"); CK(!t23_fs_lock.held && !seg, "lock / segment left");
	rcv = bad;
}
int main(int c, char **v)
{
	(void)c; cs = atoi(v[1]);
	getcontext(&tc); tc.uc_stack.ss_sp = stk; tc.uc_stack.ss_size = sizeof(stk); tc.uc_link = &mc; makecontext(&tc, run, 0); swapcontext(&mc, &tc);
	return rcv ? 1 : 0;
}
M
grep -q '^static int t23_fs_first(' "$i" && n=17 || n=12
run() { # core, inc
	{ cat "$t/head.c"; gen "$1" "$2"; cat "$t/main.c"; } | if [ $n = 12 ]; then sed '/^	case 13:/,/360: value kept/d'; else cat; fi > "$t/h.c"
	"$CC" -no-pie -std=gnu11 -O1 -w -o "$t/h" "$t/h.c" 2> "$t/err" || { head -5 "$t/err"; echo "build failed"; return 2; }
	r=0; k=0
	while [ $k -le $n ]; do timeout 10 "$t/h" $k || r=1; k=$((k + 1)); done
	return $r
}
run "$c" "$i" || { echo "t23_fs_prime_2547_host: FAIL"; exit 1; }
echo "t23_fs_prime_2547_host: ok ($((n + 1)) first clients on a primed channel)"
[ $mut = 1 ] || exit 0
k2=0; m=0
while IFS='|' read -r l w e; do
	m=$((m + 1)); cp "$c" "$t/c"; cp "$i" "$t/i"; sed -i "$e" "$t/$w"
	[ $w = c ] && s=$c || s=$i
	cmp -s "$s" "$t/$w" && { echo "t23_fs_prime_2547_host: mutation $l does not apply"; exit 1; }
	run "$t/c" "$t/i" > "$t/out" 2>&1; rc=$?
	[ $rc = 2 ] && { echo "t23_fs_prime_2547_host: mutation $l does not build"; exit 1; }
	[ $rc = 0 ] && echo "t23_fs_prime_2547_host: mutation $l survived" || k2=$((k2 + 1))
done <<'MUT'
no_fmt_check|c|s/ret = t23_fs_check_fmt(chan, arg);/ret = 0;/
no_count_check|c|s/ret = t23_fs_check_count(chan, arg);/ret = 0;/
always_drop|i|s/&& t23_fs_fmt_fits(f))$/\&\& 0)/
never_drop|i|s/&& t23_fs_fmt_fits(f))$/)/
no_state|i|s/FC32(chan, 0x2d0) == T23_MODULE_RUNNING && t23/t23/
width|i|s/f\[1\] != w || f\[2\]/f[2]/
scaler_size|i|s/f\[19\] != w || f\[20\] != h :/0 :/
sensor_size|i|s/regtrace_t23_source_sensor_width != w || regtrace_t23_source_sensor_height != h)/0)/
crop_any|i|s/&& (f\[14\] || f\[15\] || f\[16\] != w || f\[17\] != h))/)/
crop_off|i|s/&& (f\[14\] || f\[15\] ||/\&\& (/
fcrop|i|s/return !(f\[23\] & 0xff);/return 1;/
stay_primed|i|/kernel channel 0 stopped.*$/,/frame_channel_release/s/t23_fs_primed = 0;//
no_release|i|/kernel channel 0 stopped/,/^}/s/frame_channel_release(NULL, &t23_fs_kf_ch0);//
no_reopen|i|s/ret = frame_channel_open(NULL, &t23_fs_kf_ch0);/ret = 0;/
owner|i|s/^.*the channel is the user's now.*$//
no_replay|i|s/ret = frame_channel_vidioc_set_fmt(chan, .*$/ret = 0;/
no_ds|i|/buffer count/,/^}/s/set_fs(KERNEL_DS);//
any_time|i|s/ && !t23_fs_cnt\[slot\]\[0\];/;/
any_chan|i|s/ && FC32(chan, 0x2c0) == 0 && !t23/ \&\& !t23/
isr_no_call|c|s/^.*t23_fs_ch0_frame(ev\[2\], ev\[3\]);.*$//
isr_late|c|/t23_fs_ch0_frame(ev/{N;s/^\(.*\)\n\(.*\)$/\2\n\1/}
left_early|i|s/^\t\tt23_fs_refused_end = t23_fs_chn0_paddr +/\t\tt23_fs_chn0_paddr = 0; t23_fs_refused_end = t23_fs_chn0_paddr +/
left_adopted|i|s/if (!e || !y ||/if (!y ||/
left_zero|i|s/if (!e || !y ||/if (!e ||/
left_from|i|s/(y >= a && y < e)/(y > a \&\& y < e)/
left_to|i|s/(y >= a && y < e)/(y >= a \&\& y <= e)/
left_uv|i|s/ || (uv >= a && uv < e))/)/
left_never|i|s/^\tt23_fs_chn0_paddr = 0;$//
left_one|i|s/t23_fs_chn0_paddr + frame_channel_nrvbs \*/t23_fs_chn0_paddr + 1 */
left_align|i|/fs_refused_end = t23/,/;/s/((frame_channel_height + 0xf) & ~0xfU)/frame_channel_height/
MUT
[ $k2 = $m ] || { echo "t23_fs_prime_2547_host --mutate: FAILED ($k2 of $m)"; exit 1; }
echo "t23_fs_prime_2547_host --mutate: $k2/$m mutations killed"
