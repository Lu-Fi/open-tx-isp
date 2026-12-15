/*
 * Debug-only time counters (openimp #1322), the one definition: included at the end of
 * tx_isp_t32_hw.c only when TX_ISP_WTIME is set.  See tx_isp_t32_wtime.h.
 */
#include <linux/moduleparam.h>
#include <linux/spinlock.h>

static struct t32_wt *t32_wt_head;
static DEFINE_SPINLOCK(t32_wt_lock);
static ktime_t t32_wt_t0;
static u32 t32_wt_src_ent, t32_wt_src_none, t32_wt_src_nz[7], t32_wt_src_bit[7][32], t32_wt_src_combo[128];
static const char *const t32_wt_src_name[7] = { "sta", "done", "s2", "msca", "s3", "s4", "s5" };

void t32_wt_add(struct t32_wt *s, ktime_t t0, unsigned long nv0, unsigned long niv0)
{
	u64 d = ktime_to_ns(ktime_sub(ktime_get(), t0));
	unsigned long fl;

	spin_lock_irqsave(&t32_wt_lock, fl);
	if (!s->reg) {
		s->reg = true;
		s->next = t32_wt_head;
		t32_wt_head = s;
	}
	s->calls++;
	s->ns += d;
	if (d > s->max_ns)
		s->max_ns = d > 0xffffffffULL ? 0xffffffffU : (u32)d;
	s->nvcsw += current->nvcsw - nv0;
	s->nivcsw += current->nivcsw - niv0;
	spin_unlock_irqrestore(&t32_wt_lock, fl);
}

void t32_wt_isp_src(u32 sta, u32 done, u32 s2, u32 msca, u32 s3, u32 s4, u32 s5)
{
	u32 r[7] = { sta, done, s2, msca, s3, s4, s5 };
	unsigned long fl;
	int i, b, c = 0;

	spin_lock_irqsave(&t32_wt_lock, fl);
	t32_wt_src_ent++;
	for (i = 0; i < 7; i++) {
		if (!r[i])
			continue;
		c |= 1 << i;
		t32_wt_src_nz[i]++;
		for (b = 0; b < 32; b++)
			if (r[i] & (1U << b))
				t32_wt_src_bit[i][b]++;
	}
	if (!c)
		t32_wt_src_none++;
	t32_wt_src_combo[c]++;
	spin_unlock_irqrestore(&t32_wt_lock, fl);
}

static int t32_wt_set(const char *val, const struct kernel_param *kp)
{
	struct t32_wt *s;
	unsigned long fl;

	spin_lock_irqsave(&t32_wt_lock, fl);
	for (s = t32_wt_head; s; s = s->next) {
		s->calls = s->max_ns = s->nvcsw = s->nivcsw = 0;
		s->ns = 0;
	}
	t32_wt_src_ent = t32_wt_src_none = 0;
	memset(t32_wt_src_nz, 0, sizeof(t32_wt_src_nz));
	memset(t32_wt_src_bit, 0, sizeof(t32_wt_src_bit));
	memset(t32_wt_src_combo, 0, sizeof(t32_wt_src_combo));
	t32_wt_t0 = ktime_get();
	spin_unlock_irqrestore(&t32_wt_lock, fl);
	return 0;
}

static int t32_wt_get(char *buf, const struct kernel_param *kp)
{
	struct t32_wt *s;
	int n, i, b;

	n = scnprintf(buf, PAGE_SIZE, "elapsed_ns %llu frames %u\n",
		      (unsigned long long)ktime_to_ns(ktime_sub(ktime_get(), t32_wt_t0)),
		      t32_wt_src_bit[0][0]);
	for (s = t32_wt_head; s; s = s->next)
		n += scnprintf(buf + n, PAGE_SIZE - n, "w %s %u %llu %u %u %u\n", s->name, s->calls,
			       (unsigned long long)s->ns, s->max_ns, s->nvcsw, s->nivcsw);
	n += scnprintf(buf + n, PAGE_SIZE - n, "isp-src ent %u none %u\n", t32_wt_src_ent, t32_wt_src_none);
	for (i = 0; i < 7; i++) {
		if (!t32_wt_src_nz[i])
			continue;
		n += scnprintf(buf + n, PAGE_SIZE - n, "isp-src %s %u:", t32_wt_src_name[i], t32_wt_src_nz[i]);
		for (b = 0; b < 32; b++)
			if (t32_wt_src_bit[i][b])
				n += scnprintf(buf + n, PAGE_SIZE - n, " %d=%u", b, t32_wt_src_bit[i][b]);
		n += scnprintf(buf + n, PAGE_SIZE - n, "\n");
	}
	n += scnprintf(buf + n, PAGE_SIZE - n, "isp-combo");
	for (i = 0; i < 128; i++)
		if (t32_wt_src_combo[i])
			n += scnprintf(buf + n, PAGE_SIZE - n, " %02x=%u", i, t32_wt_src_combo[i]);
	n += scnprintf(buf + n, PAGE_SIZE - n, "\n");
	return n;
}

static const struct kernel_param_ops t32_wt_ops = { .set = t32_wt_set, .get = t32_wt_get };
module_param_cb(wtime, &t32_wt_ops, NULL, 0644);
