/* Host equivalence: ispcore_slake_module subdev sequence, old goto block vs ispcore_slake_subdev chain (openimp #539).
 * Every subdev: absent / no ops / no internal / no slake_module / returns 0, -0x203, -5 (3^5 .. 8^5 states, full call + log trace compared). */
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
typedef unsigned char u8;
static char trace[8192];
static void rec(const char *fmt, ...) { va_list ap; char b[256]; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap); strcat(trace, b); strcat(trace, "|"); }
#define pr_info(...) rec(__VA_ARGS__)
#define pr_err(...) rec(__VA_ARGS__)
#define isp_printf(lvl, fmt, name) rec("ISPPRINTF %s %s", (const char *)(fmt), name)
struct tx_isp_subdev;
struct internal_ops { int (*slake_module)(struct tx_isp_subdev *); };
struct sd_ops { struct internal_ops *internal; };
struct tx_isp_subdev { struct { const char *name; } module; struct sd_ops *ops; };
static int rets[5];
#define SLK(n) static int slk##n(struct tx_isp_subdev *s) { rec("slake%d:%s", n, s->module.name); return rets[n]; }
SLK(0) SLK(1) SLK(2) SLK(3) SLK(4)
static int (*fns[5])(struct tx_isp_subdev *) = { slk0, slk1, slk2, slk3, slk4 };
static const char *nm[5] = { "csi", "vic", "fs", "core", "sensor" };
#include "slake_new.inc"
static void old_run(struct tx_isp_subdev *csi_sd, struct tx_isp_subdev *vic_sd, struct tx_isp_subdev *core_sd, struct tx_isp_subdev *fs_sd, struct tx_isp_subdev *sensor_sd)
{
#include "slake_old.inc"
	rec("CLOCKS");
}
static void new_run(struct tx_isp_subdev *csi_sd, struct tx_isp_subdev *vic_sd, struct tx_isp_subdev *core_sd, struct tx_isp_subdev *fs_sd, struct tx_isp_subdev *sensor_sd)
{
#include "slake_new_call.inc"
	rec("CLOCKS");
}
int main(void)
{
	static struct internal_ops io[5]; static struct sd_ops op[5]; static struct tx_isp_subdev sd[5];
	int rv[3] = { 0, -0x203, -5 }, n = 0, bad = 0, errs = 0;
	for (int s = 0; s < 8 * 8 * 8 * 8 * 8; s++) {
		int x = s;
		struct tx_isp_subdev *p[5];
		for (int i = 0; i < 5; i++) {
			int st = x % 8; x /= 8;     /* 0 absent 1 no ops 2 no internal 3 no slake 4..6 returns rv[st-4] 7 returns rv[0] */
			sd[i].module.name = nm[i]; sd[i].ops = &op[i]; op[i].internal = &io[i]; io[i].slake_module = fns[i];
			p[i] = &sd[i]; rets[i] = rv[st >= 4 && st <= 6 ? st - 4 : 0];
			if (st == 0) p[i] = NULL; else if (st == 1) sd[i].ops = NULL; else if (st == 2) op[i].internal = NULL; else if (st == 3) io[i].slake_module = NULL;
		}
		char a[8192], b[8192];
		trace[0] = 0; old_run(p[0], p[1], p[2], p[3], p[4]); strcpy(a, trace);
		trace[0] = 0; new_run(p[0], p[1], p[2], p[3], p[4]); strcpy(b, trace);
		n++; if (strstr(a, "failed")) errs++;
		if (strcmp(a, b)) { if (bad++ < 3) printf("DIFF state %d\n old %s\n new %s\n", s, a, b); }
	}
	printf("t31_large slake_subdevs: %d/%d traces equal (%d with the error path)\n", n - bad, n, errs);
	return bad != 0;
}
