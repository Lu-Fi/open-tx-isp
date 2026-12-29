/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Hand oracle (openimp #1820) for the T32 / T33 frame channel glue of driver/t32/tx_isp_t32_fs.c: t32_fs_done_irq,
 * t32_fs_dqbuf, t32_fs_ioctl, t32_fs_release, t32_fs_init, t32_fs_register, t32_fs_deregister, t32_fs_exit.
 * These are our own functions (no vendor function of these names, tools/ko_emu/t3x_alias.tsv NOVENDOR), so the
 * reference is an independent model written here from the documented behaviour; the bodies under test are cut out
 * of the driver source by check_ho1224_t32_fs.sh (HO_INC) and run on random and edge states.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include <errno.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
#define __user
#define __aligned(n) __attribute__((aligned(n)))
#define container_of(p, t, m) ((t *)((char *)(p) - offsetof(t, m)))

static int fails;
#define CHECK(c, ...) do { if (!(c)) { if (fails < 20) { printf("FAIL %s:%d ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } fails++; } } while (0)

/* ---- kernel shims that record what the code does ---- */
typedef struct { int held, taken, bad; } spinlock_t;
struct mutex { int held, taken, bad; };
typedef struct { int wakes, init; } wait_queue_head_t;
struct timeval { long tv_sec, tv_usec; };
struct file_operations { int unused; };
struct miscdevice { int minor; const char *name; const struct file_operations *fops; };
struct file { void *private_data; };
struct inode { int unused; };
#define MISC_DYNAMIC_MINOR 255

static void (*unlock_hook)(void);	/* runs right after a spinlock is dropped (an interrupt gets in) */
static void sp_lock(spinlock_t *l) { if (l->held) l->bad++; l->held = 1; l->taken++; }
static void sp_unlock(spinlock_t *l) { if (!l->held) l->bad++; l->held = 0; if (unlock_hook) unlock_hook(); }
#define spin_lock(l) sp_lock(l)
#define spin_unlock(l) sp_unlock(l)
#define spin_lock_irqsave(l, fl) do { (fl) = 0x5a; sp_lock(l); } while (0)
#define spin_unlock_irqrestore(l, fl) do { if ((fl) != 0x5a) (l)->bad++; sp_unlock(l); } while (0)
#define spin_lock_init(l) memset((l), 0, sizeof(*(l)))
static void mutex_lock(struct mutex *m) { if (m->held) m->bad++; m->held = 1; m->taken++; }
static void mutex_unlock(struct mutex *m) { if (!m->held) m->bad++; m->held = 0; }
#define mutex_init(m) memset((m), 0, sizeof(*(m)))
#define init_waitqueue_head(w) do { (w)->wakes = 0; (w)->init = 1; } while (0)

static void t32_g_wr32(u8 *p, u32 off, u32 v) { memcpy(p + off, &v, 4); }
static u32 g_rd32(const u8 *p, u32 off) { u32 v; memcpy(&v, p + off, 4); return v; }

#include HO_DEFS	/* #define lines cut from tx_isp_t32_abi.h, _msca.h, _fch.h, _fch_dq.h, _fs_pm.h */
static u32 t32_dq_frame_type(int direct) { return direct ? T32_DQ_FTYPE_IVDC : T32_DQ_FTYPE_DDR; }

#include HO_TYPES	/* T32_FS_MAX_BUFS ... struct t32_fchan, fchan[] and T32_FS_POP_MAX from tx_isp_t32_fs.c */

/* event log */
enum { E_POP, E_PUSH, E_WAKE, E_STAMP, E_SOFF, E_REQ, E_REG, E_DEREG, E_STOPALL, E_SETFMT, E_GETFMT, E_QBUF, E_SON, E_SOFFU,
       E_LISTEN, E_CLR, E_PRINT };
static struct ev { int t; u32 a, b, c; } evs[256];
static int nev;
static void ev(int t, u32 a, u32 b, u32 c) { if (nev < 256) { evs[nev].t = t; evs[nev].a = a; evs[nev].b = b; evs[nev].c = c; } nev++; }

/* MSCA done FIFO per channel: entries, or "never empty" */
static struct { u32 y[32], uv[32]; int n, rd, stuck; } fifo[8];
static int pops_unlocked, push_unlocked;
static int t32_hw_msca_pop_done(int c, u32 *y, u32 *uv)
{
	if (!fchan[c].lock.held)
		pops_unlocked++;
	ev(E_POP, c, 0, 0);
	if (nev > 100000) { printf("FAIL unbounded MSCA drain (channel %d)\n", c); exit(1); }
	if (fifo[c].stuck) { *y = fifo[c].y[0]; *uv = fifo[c].uv[0]; return 0; }
	if (fifo[c].rd >= fifo[c].n)
		return -1;
	*y = fifo[c].y[fifo[c].rd]; *uv = fifo[c].uv[fifo[c].rd]; fifo[c].rd++;
	return 0;
}
static void t32_hw_msca_push(int c, u32 y, u32 uv) { if (!fchan[c].lock.held) push_unlocked++; ev(E_PUSH, c, y, uv); }
static long stamp_ctr;
static void fs_stamp(struct timeval *tv) { tv->tv_sec = 1000 + stamp_ctr; tv->tv_usec = 7 * stamp_ctr; stamp_ctr++; ev(E_STAMP, 0, 0, 0); }
static int wake_locked;
static void wake_up_interruptible(wait_queue_head_t *w)
{
	struct t32_fchan *f = container_of(w, struct t32_fchan, wq);

	if (f->lock.held)
		wake_locked++;
	w->wakes++; ev(E_WAKE, f->ch, 0, 0);
}
static u32 sensor_fps = 0x190001;
#define CSC_MODE 5
static u32 t32_hw_csc_mode(void) { return 0x100 | CSC_MODE; }
static u32 t32_core_sensor_fps(void) { return sensor_fps; }

/* user copies with fault injection: the n-th copy fails */
static int cfu_fail, ctu_fail, cfu_n, ctu_n;
static unsigned long copy_from_user(void *d, const void *s, unsigned long n) { if (++cfu_n == cfu_fail) return n; memcpy(d, s, n); return 0; }
static unsigned long copy_to_user(void *d, const void *s, unsigned long n) { if (++ctu_n == ctu_fail) return n; memcpy(d, s, n); return 0; }

static int soff_no_mutex, table_no_lock, table_before_soff, req_bad_state;
static void t32_fs_streamoff_locked(struct t32_fchan *f) { if (!f->op.held) soff_no_mutex++; if (f->lock.held) soff_no_mutex++; f->streaming = 0; ev(E_SOFF, f->ch, 0, 0); }
static void t32_fs_streamoff(struct t32_fchan *f) { if (f->op.held) soff_no_mutex++; f->streaming = 0; ev(E_SOFFU, f->ch, 0, 0); }
static int ivdc_direct_ch = -1, ivdc_req_ret, son_ret, qbuf_ret, listen_ret, setfmt_ret, getfmt_ret;
static int t32_ivdc_direct(int ch) { return ch == ivdc_direct_ch; }
static int t32_ivdc_reqbufs(u32 n)
{
	struct t32_fchan *f = &fchan[ivdc_direct_ch];

	if (!f->op.held || f->lock.held || f->nbufs != (int)n || !f->direct)
		req_bad_state++;
	ev(E_REQ, n, 0, 0);
	return ivdc_req_ret;
}
static int t32_fs_qbuf(struct t32_fchan *f, u32 *w) { ev(E_QBUF, f->ch, w[0], 0); w[3] = 0x2002; return qbuf_ret; }
static int t32_fs_streamon(struct t32_fchan *f) { ev(E_SON, f->ch, 0, 0); return son_ret; }
static int t32_fs_listen(struct t32_fchan *f, u32 *count) { ev(E_LISTEN, f->ch, 0, 0); *count = 0x77; return listen_ret; }
#define t32_frame_channel_vidioc_set_fmt(os, z, d, vch, arg) (ev(E_SETFMT, (u32)((vch) - (u8 *)fchan), (arg), 0), setfmt_ret)
#define t32_frame_channel_vidioc_get_fmt(os, vch, arg) (ev(E_GETFMT, (u32)((vch) - (u8 *)fchan), (arg), 0), getfmt_ret)
static int printed;
#define isp_printf(lvl, ...) (printed++, 0)
static void *fs_memset(void *d, int v, size_t n)
{
	int c;

	for (c = 0; c < T32_MSCA_CHANNELS; c++)
		if (d == (void *)fchan[c].buf) {
			if (!fchan[c].lock.held || !fchan[c].op.held)
				table_no_lock++;
			if (!nev || evs[nev - 1].t != E_SOFF)
				table_before_soff++;
			ev(E_CLR, c, (u32)n, 0);
		}
	return memset(d, v, n);
}
static int reg_fail_at = -1, reg_ret = -16;
static int misc_register(struct miscdevice *m) { int c = (int)(container_of(m, struct t32_fchan, misc) - fchan); ev(E_REG, c, 0, 0); return c == reg_fail_at ? reg_ret : 0; }
static void misc_deregister(struct miscdevice *m) { ev(E_DEREG, (u32)(container_of(m, struct t32_fchan, misc) - fchan), 0, 0); }
static void t32_fs_stop_all(void) { ev(E_STOPALL, 0, 0, 0); }
static const struct file_operations t32_fs_fops;

#define memset fs_memset
#include HO_FUNCS	/* the eight function bodies, cut from tx_isp_t32_fs.c */
#undef memset

/* ---- random states ---- */
static u64 rs = 0x1224c0ffee123457ULL;
static u32 rnd(void) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return (u32)(rs >> 11); }

static void reset_mocks(void)
{
	int c;

	nev = 0; pops_unlocked = push_unlocked = wake_locked = 0; unlock_hook = NULL;
	cfu_fail = ctu_fail = cfu_n = ctu_n = 0; soff_no_mutex = table_no_lock = table_before_soff = req_bad_state = 0;
	ivdc_direct_ch = -1; ivdc_req_ret = son_ret = qbuf_ret = listen_ret = setfmt_ret = getfmt_ret = 0; printed = 0;
	reg_fail_at = -1;
	for (c = 0; c < T32_MSCA_CHANNELS; c++) {
		memset(&fchan[c].lock, 0, sizeof(fchan[c].lock));
		memset(&fchan[c].op, 0, sizeof(fchan[c].op));
		fchan[c].wq.wakes = 0;
	}
}

static void rand_chan(struct t32_fchan *f, int c)
{
	int i, st;

	memset(f, 0, sizeof(*f));
	f->ch = c;
	f->nbufs = rnd() % (T32_FS_MAX_BUFS + 1);
	f->streaming = rnd() & 1;
	f->direct = !(rnd() % 4);
	f->seq = rnd() % 5 ? rnd() : 0xfffffffeU + rnd() % 2;
	f->frames = rnd(); f->drops = rnd(); f->unmatched = rnd() % 3 ? rnd() : 0xffffffffU;
	f->done_rd = rnd() % T32_FS_MAX_BUFS;
	for (i = 0; i < T32_FS_MAX_BUFS; i++) {
		int k;

		for (k = 0; k < T32_QBUF_WORDS; k++)
			f->buf[i].w[k] = rnd();
		f->buf[i].w[T32_QBUF_Y_PA_WORD] = 0x1000 * (1 + rnd() % 10);	/* few addresses: matches and doubles */
		st = rnd() % 6;
		f->buf[i].state = st > 3 ? BUF_HW : st;
		f->buf[i].seq = rnd();
		f->buf[i].ts.tv_sec = rnd(); f->buf[i].ts.tv_usec = rnd() % 1000000;
		f->done[i] = rnd() % T32_FS_MAX_BUFS;
	}
	/* a consistent done FIFO: the DONE buffers, in some order, never more than fit */
	f->done_n = 0;
	for (i = 0; i < f->nbufs; i++)
		if (f->buf[i].state == BUF_DONE)
			f->done[(f->done_rd + f->done_n++) % T32_FS_MAX_BUFS] = i;
}

/* ---- model of t32_fs_done_irq: what one channel done must do ---- */
struct exp { struct ev e[256]; int n; };
static void xev(struct exp *x, int t, u32 a, u32 b, u32 c) { if (x->n < 256) { x->e[x->n].t = t; x->e[x->n].a = a; x->e[x->n].b = b; x->e[x->n].c = c; } x->n++; }

static void model_done(struct t32_fchan *m, int c, struct exp *x, long *stamp)
{
	int pops = 0, rd = 0, woke = 0, cut = 0;

	for (;;) {
		u32 y;
		int i, hit = -1;

		if (pops == T32_FS_MAX_BUFS + 1) { cut = 1; break; }	/* never more than the pushed buffers + the IVDC address */
		xev(x, E_POP, c, 0, 0);
		if (!fifo[c].stuck && rd >= fifo[c].n)
			break;
		y = fifo[c].stuck ? fifo[c].y[0] : fifo[c].y[rd++];
		pops++;
		if (m->direct)
			continue;
		for (i = 0; i < m->nbufs && hit < 0; i++)
			if (m->buf[i].state == BUF_HW && m->buf[i].w[T32_QBUF_Y_PA_WORD] == y)
				hit = i;
		if (hit < 0) { m->unmatched++; continue; }
		m->buf[hit].state = BUF_DONE;
		m->buf[hit].seq = m->seq++;
		m->buf[hit].ts.tv_sec = 1000 + *stamp; m->buf[hit].ts.tv_usec = 7 * *stamp; (*stamp)++;
		xev(x, E_STAMP, 0, 0, 0);
		m->done[(m->done_rd + m->done_n) % T32_FS_MAX_BUFS] = hit; m->done_n++;
		m->frames++;
		woke = 1;
	}
	if (cut)
		m->unmatched++;
	if (m->direct && m->streaming)
		xev(x, E_PUSH, c, T32_IVDC_Y_ADDR(0), T32_IVDC_UV_ADDR(0));
	if (woke)
		xev(x, E_WAKE, c, 0, 0);
}

static int chan_eq(const struct t32_fchan *a, const struct t32_fchan *b)
{
	int i;

	if (a->ch != b->ch || a->nbufs != b->nbufs || a->streaming != b->streaming || a->done_rd != b->done_rd ||
	    a->done_n != b->done_n || a->seq != b->seq || a->frames != b->frames || a->drops != b->drops ||
	    a->unmatched != b->unmatched || a->direct != b->direct || a->ivdc_next != b->ivdc_next ||
	    memcmp(a->done, b->done, sizeof(a->done)) || memcmp(a->vch, b->vch, sizeof(a->vch)))
		return 0;
	for (i = 0; i < T32_FS_MAX_BUFS; i++)
		if (memcmp(a->buf[i].w, b->buf[i].w, sizeof(a->buf[i].w)) || a->buf[i].state != b->buf[i].state ||
		    a->buf[i].seq != b->buf[i].seq || a->buf[i].ts.tv_sec != b->buf[i].ts.tv_sec ||
		    a->buf[i].ts.tv_usec != b->buf[i].ts.tv_usec)
			return 0;
	return 1;
}

static int evs_eq(const struct exp *x)
{
	int i;

	if (x->n != nev || nev > 256)
		return 0;
	for (i = 0; i < nev; i++)
		if (x->e[i].t != evs[i].t || x->e[i].a != evs[i].a || x->e[i].b != evs[i].b || x->e[i].c != evs[i].c)
			return 0;
	return 1;
}

static struct t32_fchan model[T32_MSCA_CHANNELS];
static struct exp X;

static void test_done_irq(int rounds)
{
	int r, c, i, cuts = 0, hits = 0, miss = 0, directs = 0;

	for (r = 0; r < rounds; r++) {
		u32 done = r < 8 ? (u32)r : rnd() % 3 ? rnd() & 0xff : rnd();
		long stamp;

		reset_mocks();
		for (c = 0; c < T32_MSCA_CHANNELS; c++) {
			rand_chan(&fchan[c], c);
			fifo[c].n = rnd() % 3 ? rnd() % 4 : rnd() % 14; fifo[c].rd = 0;
			fifo[c].stuck = !(rnd() % 9);
			for (i = 0; i < 32; i++) { fifo[c].y[i] = 0x1000 * (1 + rnd() % 11); fifo[c].uv[i] = rnd(); }
			if (r == 8) { fifo[c].n = T32_FS_MAX_BUFS + 1; fifo[c].stuck = 0; }	/* exactly the bound, then empty */
			if (r == 9) { fifo[c].n = T32_FS_MAX_BUFS; fifo[c].stuck = 0; }
			if (r == 10) { fifo[c].n = T32_FS_MAX_BUFS + 2; fifo[c].stuck = 0; }
		}
		memcpy(model, fchan, sizeof(model));
		X.n = 0; stamp = stamp_ctr;
		for (c = 0; c < T32_MSCA_CHANNELS; c++)
			if (done & (1U << c)) {
				u32 um = model[c].unmatched, fr = model[c].frames;

				model_done(&model[c], c, &X, &stamp);
				directs += model[c].direct; hits += model[c].frames != fr;
				miss += model[c].unmatched != um; cuts += fifo[c].stuck || fifo[c].n > T32_FS_MAX_BUFS;
			}
		t32_fs_done_irq(done);
		for (c = 0; c < T32_MSCA_CHANNELS; c++) {
			struct t32_fchan a = fchan[c], b = model[c];

			CHECK(chan_eq(&a, &b), "done_irq r%d ch%d state differs (done %#x direct %d fifo %d stuck %d)", r, c, done, b.direct, fifo[c].n, fifo[c].stuck);
			CHECK(!fchan[c].lock.held && !fchan[c].lock.bad, "done_irq r%d ch%d lock left held / unbalanced", r, c);
			CHECK(fchan[c].lock.taken == !!(done & (1U << c)), "done_irq r%d ch%d lock taken %d", r, c, fchan[c].lock.taken);
		}
		CHECK(evs_eq(&X), "done_irq r%d calls differ (%d vs %d)", r, nev, X.n);
		CHECK(!pops_unlocked && !push_unlocked && !wake_locked, "done_irq r%d FIFO touched outside the lock / wake inside", r);
	}
	CHECK(cuts > rounds / 40 && hits > rounds / 10 && miss > rounds / 10 && directs > rounds / 10, "done_irq coverage cuts %d hits %d miss %d direct %d", cuts, hits, miss, directs);
}

/* ---- t32_fs_dqbuf ---- */
static struct t32_fbuf *irq_buf;
static void irq_restamp(void) { if (irq_buf) { irq_buf->ts.tv_sec = 0x0bad; irq_buf->ts.tv_usec = 0x0bad; irq_buf->seq = 0x0bad0bad; } }

static void test_dqbuf(int rounds)
{
	int r, k, empties = 0, requeued = 0;

	for (r = 0; r < rounds; r++) {
		struct t32_fchan *f = &fchan[r % T32_MSCA_CHANNELS], m;
		u32 w[T32_QBUF_WORDS], e[T32_QBUF_WORDS];
		int ret, i;

		reset_mocks();
		rand_chan(f, r % T32_MSCA_CHANNELS);
		if (!(r % 7)) f->done_n = 0;
		if (r % 7 == 1 && !f->done_n) { f->done[f->done_rd] = rnd() % T32_FS_MAX_BUFS; f->done_n = 1; }
		if (r % 11 == 2) f->done_rd = T32_FS_MAX_BUFS - 1;	/* wrap */
		sensor_fps = rnd();
		for (k = 0; k < T32_QBUF_WORDS; k++)
			w[k] = e[k] = rnd();
		m = *f;
		i = m.done[m.done_rd];
		irq_buf = m.done_n ? &f->buf[i] : NULL;
		unlock_hook = irq_restamp;	/* the IVDC interrupt stamps the buffer as soon as the lock is free (#1516) */
		ret = t32_fs_dqbuf(f, w);
		unlock_hook = NULL;
		if (!m.done_n) {
			empties++;
			CHECK(ret == -EAGAIN && !memcmp(w, e, sizeof(w)) && chan_eq(f, &m), "dqbuf r%d empty: ret %d / state touched", r, ret);
		} else {
			memcpy(e, m.buf[i].w, sizeof(e));
			e[0] = i; e[2] = 0; e[3] = 0x2004; e[5] = (u32)m.buf[i].ts.tv_sec; e[6] = (u32)m.buf[i].ts.tv_usec;
			e[11] = m.buf[i].seq; e[15] = sensor_fps; e[20] = CSC_MODE; e[22] = m.direct ? 3 : 0;
			m.done_rd = (m.done_rd + 1) % T32_FS_MAX_BUFS; m.done_n--;
			m.buf[i].state = m.direct && m.streaming ? BUF_HW : BUF_IDLE;
			requeued += m.buf[i].state == BUF_HW;
			m.buf[i].ts.tv_sec = 0x0bad; m.buf[i].ts.tv_usec = 0x0bad; m.buf[i].seq = 0x0bad0bad;	/* the hook */
			CHECK(ret == 0, "dqbuf r%d ret %d", r, ret);
			for (k = 0; k < T32_QBUF_WORDS; k++)
				CHECK(w[k] == e[k], "dqbuf r%d word %d %#x != %#x", r, k, w[k], e[k]);
			CHECK(chan_eq(f, &m), "dqbuf r%d state differs", r);
		}
		CHECK(!f->lock.held && !f->lock.bad && f->lock.taken == 1 && !nev, "dqbuf r%d lock %d/%d/%d calls %d", r, f->lock.held, f->lock.bad, f->lock.taken, nev);
	}
	CHECK(empties > rounds / 10 && requeued > rounds / 40, "dqbuf coverage empty %d requeued %d", empties, requeued);
}

/* ---- t32_fs_ioctl / release ---- */
static long do_ioctl(struct t32_fchan *f, u32 cmd, void *arg)
{
	struct file fl = { &f->misc };

	return t32_fs_ioctl(&fl, cmd, (unsigned long)arg);
}

static void locks_ok(const char *what, int r, struct t32_fchan *f, int sp, int mu)
{
	CHECK(!f->lock.held && !f->lock.bad && !f->op.held && !f->op.bad, "%s r%d lock left / unbalanced", what, r);
	CHECK(f->lock.taken == sp && f->op.taken == mu, "%s r%d spinlock taken %d (want %d) mutex %d (want %d)", what, r, f->lock.taken, sp, f->op.taken, mu);
}

static void test_reqbufs(int rounds)
{
	int r, k;

	for (r = 0; r < rounds; r++) {
		int c = r % T32_MSCA_CHANNELS, direct, fault = r % 9 == 3 ? 1 + r % 2 : 0;
		struct t32_fchan *f = &fchan[c], m;
		u32 rq[5], in[5], n;
		long ret, want;

		reset_mocks();
		rand_chan(f, c);
		for (k = 0; k < 5; k++)
			rq[k] = in[k] = rnd();
		rq[0] = in[0] = r % 5 == 0 ? 0 : r % 5 == 1 ? T32_FS_MAX_BUFS + rnd() % 3 : r % 5 == 2 ? rnd() : rnd() % (T32_FS_MAX_BUFS + 1);
		n = in[0] > T32_FS_MAX_BUFS ? T32_FS_MAX_BUFS : in[0];
		if (r % 3 == 0) ivdc_direct_ch = c;
		direct = n && ivdc_direct_ch == c;
		ivdc_req_ret = r % 4 == 1 ? -12 : 0;
		if (fault == 1) cfu_fail = 1;
		if (fault == 2) ctu_fail = 1;
		m = *f;
		ret = do_ioctl(f, T32_IOC_FS_REQBUFS, rq);
		if (fault == 1) {
			CHECK(ret == -EFAULT && chan_eq(f, &m) && !nev, "reqbufs r%d read fault: ret %ld / state touched", r, ret);
			locks_ok("reqbufs fault", r, f, 0, 0);
			continue;
		}
		m.streaming = 0; memset(m.buf, 0, sizeof(m.buf));
		if (direct && ivdc_req_ret) {
			m.nbufs = 0; m.direct = 0; want = ivdc_req_ret;
		} else {
			m.nbufs = (int)n; m.direct = direct; want = fault == 2 ? -EFAULT : 0;
		}
		CHECK(ret == want, "reqbufs r%d ret %ld want %ld", r, ret, want);
		CHECK(chan_eq(f, &m), "reqbufs r%d state differs (n %u direct %d)", r, n, direct);
		CHECK(nev == 2 + direct && evs[0].t == E_SOFF && evs[0].a == (u32)c && evs[1].t == E_CLR && evs[1].b == sizeof(f->buf) &&
		      (!direct || (evs[2].t == E_REQ && evs[2].a == n)), "reqbufs r%d calls %d", r, nev);
		CHECK(!soff_no_mutex && !table_no_lock && !table_before_soff && !req_bad_state, "reqbufs r%d outside f->op / f->lock (%d %d %d %d)", r, soff_no_mutex, table_no_lock, table_before_soff, req_bad_state);
		locks_ok("reqbufs", r, f, 1 + (direct && ivdc_req_ret), 1);
		if ((direct && ivdc_req_ret) || fault == 2)
			CHECK(!memcmp(rq, in, sizeof(rq)), "reqbufs r%d answer written on an error", r);
		else
			CHECK(rq[0] == n && !memcmp(rq + 1, in + 1, 16), "reqbufs r%d answer %u want %u", r, rq[0], n);
		CHECK(printed == (n && !(direct && ivdc_req_ret)), "reqbufs r%d log lines %d", r, printed);
	}
}

static void test_ioctl_rest(int rounds)
{
	int r, k;

	for (r = 0; r < rounds; r++) {
		int c = r % T32_MSCA_CHANNELS, what = r % 12;
		struct t32_fchan *f = &fchan[c], m;
		u32 w[T32_QBUF_WORDS], e[T32_QBUF_WORDS], v = rnd(), v0 = v, arg = rnd();
		long ret, sub = r % 5 == 4 ? -(long)(1 + rnd() % 30) : 0;

		reset_mocks();
		rand_chan(f, c);
		if (what == 3 && !f->done_n) { f->buf[0].state = BUF_DONE; f->done[f->done_rd] = 0; f->done_n = 1; if (!f->nbufs) f->nbufs = 1; }
		for (k = 0; k < T32_QBUF_WORDS; k++)
			w[k] = e[k] = rnd();
		m = *f;
		switch (what) {
		case 0:	/* SET_FORMAT / GET_FORMAT go to the ported vendor functions with the channel's block and the raw arg */
			setfmt_ret = (int)sub;
			ret = t32_fs_ioctl(&(struct file){ &f->misc }, T32_IOC_FS_SET_FORMAT, arg);
			CHECK(ret == sub && nev == 1 && evs[0].t == E_SETFMT && evs[0].a == (u32)(f->vch - (u8 *)fchan) && evs[0].b == arg, "set_fmt r%d", r);
			break;
		case 1:
			getfmt_ret = (int)sub;
			ret = t32_fs_ioctl(&(struct file){ &f->misc }, T32_IOC_FS_GET_FORMAT, arg);
			CHECK(ret == sub && nev == 1 && evs[0].t == E_GETFMT && evs[0].a == (u32)(f->vch - (u8 *)fchan) && evs[0].b == arg, "get_fmt r%d", r);
			break;
		case 2:	/* QBUF: words in, helper, words out only on success */
			qbuf_ret = (int)sub; if (r % 7 == 0) cfu_fail = 1; if (r % 7 == 1) ctu_fail = 1;
			ret = do_ioctl(f, T32_IOC_FS_QBUF, w);
			if (cfu_fail) CHECK(ret == -EFAULT && !nev && !memcmp(w, e, sizeof(w)), "qbuf r%d read fault", r);
			else if (sub) CHECK(ret == sub && nev == 1 && !memcmp(w, e, sizeof(w)), "qbuf r%d error %ld passes words back", r, ret);
			else if (ctu_fail) CHECK(ret == -EFAULT && nev == 1, "qbuf r%d write fault", r);
			else { e[3] = 0x2002; CHECK(ret == 0 && nev == 1 && evs[0].t == E_QBUF && evs[0].b == e[0] && !memcmp(w, e, sizeof(w)), "qbuf r%d", r); }
			break;
		case 3:	/* DQBUF through the real t32_fs_dqbuf */
			if (r % 7 == 0) cfu_fail = 1;
			if (r % 7 == 1) ctu_fail = 1;
			ret = do_ioctl(f, T32_IOC_FS_DQBUF, w);
			if (cfu_fail) CHECK(ret == -EFAULT && chan_eq(f, &m), "dqbuf ioctl r%d read fault", r);
			else if (ctu_fail) CHECK(ret == -EFAULT && f->done_n == m.done_n - 1, "dqbuf ioctl r%d write fault", r);
			else CHECK(ret == 0 && w[0] == (u32)m.done[m.done_rd] && w[3] == 0x2004 && w[20] == CSC_MODE && f->done_n == m.done_n - 1, "dqbuf ioctl r%d ret %ld", r, ret);
			break;
		case 4:	/* DQBUF with nothing done */
			f->done_n = 0; m = *f;
			ret = do_ioctl(f, T32_IOC_FS_DQBUF, w);
			CHECK(ret == -EAGAIN && !memcmp(w, e, sizeof(w)) && ctu_n == 0, "dqbuf ioctl r%d empty ret %ld", r, ret);
			break;
		case 5:
			son_ret = (int)sub; if (r % 7 == 0) cfu_fail = 1;
			ret = do_ioctl(f, T32_IOC_FS_STREAMON, &v);
			if (cfu_fail) CHECK(ret == -EFAULT && !nev, "streamon r%d fault", r);
			else CHECK(ret == sub && nev == 1 && evs[0].t == E_SON && evs[0].a == (u32)c, "streamon r%d", r);
			break;
		case 6:
			if (r % 7 == 0) cfu_fail = 1;
			ret = do_ioctl(f, T32_IOC_FS_STREAMOFF, &v);
			if (cfu_fail) CHECK(ret == -EFAULT && !nev, "streamoff r%d fault", r);
			else CHECK(ret == 0 && nev == 1 && evs[0].t == E_SOFFU && evs[0].a == (u32)c && !soff_no_mutex, "streamoff r%d", r);
			break;
		case 7:
			listen_ret = (int)sub; if (r % 7 == 0) ctu_fail = 1;
			ret = do_ioctl(f, T32_IOC_FS_LISTEN_BUF, &v);
			if (sub) CHECK(ret == sub && v == v0 && nev == 1, "listen r%d error", r);
			else if (ctu_fail) CHECK(ret == -EFAULT, "listen r%d fault", r);
			else CHECK(ret == 0 && v == 0x77 && nev == 1 && evs[0].t == E_LISTEN, "listen r%d", r);
			break;
		case 8:
			if (r % 7 == 0) cfu_fail = 1;
			ret = do_ioctl(f, T32_IOC_FS_SET_BANKS, &v);
			CHECK(ret == (cfu_fail ? -EFAULT : 0) && !nev && chan_eq(f, &m), "set_banks r%d", r);
			break;
		default: {	/* unknown commands (QUERYBUF is not served): -ENOTTY, nothing touched, one log line */
			u32 cmd = what == 9 ? T32_IOC_FS_QUERYBUF : what == 10 ? T32_IOC_FS_REQBUFS ^ (1U << (rnd() % 32)) : rnd();

			if (cmd >= T32_IOC_FS_SET_FORMAT && cmd <= T32_IOC_FS_LISTEN_BUF && cmd != T32_IOC_FS_QUERYBUF)
				break;
			ret = do_ioctl(f, cmd, w);
			CHECK(ret == -ENOTTY && !nev && chan_eq(f, &m) && printed == 1 && !cfu_n && !ctu_n, "unknown ioctl %#x r%d ret %ld", cmd, r, ret);
			break; }
		}
		CHECK(!f->lock.held && !f->lock.bad && !f->op.held && !f->op.bad, "ioctl r%d what %d lock left", r, what);
	}
}

static void test_release(int rounds)
{
	int r;

	for (r = 0; r < rounds; r++) {
		int c = r % T32_MSCA_CHANNELS;
		struct t32_fchan *f = &fchan[c], m;
		struct file fl = { &f->misc };
		struct inode in;
		int ret;

		reset_mocks();
		rand_chan(f, c);
		if (r < 3) { f->streaming = 1; f->nbufs = T32_FS_MAX_BUFS; f->direct = 1; }
		m = *f;
		ret = t32_fs_release(&in, &fl);
		m.streaming = 0; m.nbufs = 0; m.direct = 0;	/* the buffers stay as they are, only out of reach */
		CHECK(ret == 0 && chan_eq(f, &m), "release r%d ret %d / state differs", r, ret);
		CHECK(nev == 1 && evs[0].t == E_SOFF && evs[0].a == (u32)c && !soff_no_mutex, "release r%d stream off calls %d", r, nev);
		locks_ok("release", r, f, 1, 1);
	}
}

/* ---- init / register / deregister / exit ---- */
static void test_life(void)
{
	int c, k, ret;
	char nm[16];

	reset_mocks();
	memset(fchan, 0xa5, sizeof(fchan));
	ret = t32_fs_init();
	CHECK(ret == 0 && !nev, "init ret %d, %d device / hardware calls (devices appear in t32_fs_register, #1516)", ret, nev);
	for (c = 0; c < T32_MSCA_CHANNELS; c++) {
		struct t32_fchan *f = &fchan[c];

		snprintf(nm, sizeof(nm), "framechan%d", c);
		CHECK(f->ch == c && g_rd32(f->vch, T32_FCH_REMOTE) == (u32)c && g_rd32(f->vch, T32_FCH_INDEX) == (u32)c, "init ch%d ids", c);
		CHECK(!f->lock.held && !f->op.held && f->wq.init == 1 && !strcmp(f->name, nm), "init ch%d locks / name %s", c, f->name);
		CHECK(f->misc.minor == MISC_DYNAMIC_MINOR && f->misc.name == f->name && f->misc.fops == &t32_fs_fops, "init ch%d misc", c);
	}
	for (k = -1; k < T32_MSCA_CHANNELS; k++) {
		reset_mocks();
		reg_fail_at = k; reg_ret = -16 - k;
		ret = t32_fs_register();
		if (k < 0) {
			CHECK(ret == 0 && nev == T32_MSCA_CHANNELS, "register ret %d calls %d", ret, nev);
			for (c = 0; c < T32_MSCA_CHANNELS; c++)
				CHECK(evs[c].t == E_REG && evs[c].a == (u32)c, "register order");
		} else {
			CHECK(ret == reg_ret && nev == 2 * k + 1, "register fail at %d: ret %d calls %d", k, ret, nev);
			for (c = 0; c <= k; c++)
				CHECK(evs[c].t == E_REG && evs[c].a == (u32)c, "register fail at %d: order", k);
			for (c = 0; c < k; c++)		/* undone newest first, the failed one is not deregistered */
				CHECK(evs[k + 1 + c].t == E_DEREG && evs[k + 1 + c].a == (u32)(k - 1 - c), "register fail at %d: unwind", k);
		}
	}
	reset_mocks();
	t32_fs_deregister();
	CHECK(nev == T32_MSCA_CHANNELS, "deregister calls %d", nev);
	for (c = 0; c < T32_MSCA_CHANNELS && c < nev; c++)
		CHECK(evs[c].t == E_DEREG && evs[c].a == (u32)c, "deregister ch%d", c);
	reset_mocks();
	t32_fs_exit();
	CHECK(nev == 1 && evs[0].t == E_STOPALL, "exit: %d calls, want only the stream stop (devices are gone before, #1516)", nev);
}

int main(int argc, char **argv)
{
	int n = argc > 1 ? atoi(argv[1]) : 20000;

	test_life();
	test_done_irq(n);
	test_dqbuf(n);
	test_reqbufs(n);
	test_ioctl_rest(n);
	test_release(n / 10);
	if (fails)
		printf("ho1224_t32_fs_host: %d FAILED\n", fails);
	else
		printf("ho1224_t32_fs_host: ok (%d states per function)\n", n);
	return fails ? 1 : 0;
}
