#!/usr/bin/env python3
# t30_lifecycle_2071_host.py   (Lu-Fi/openimp #2071)
# T30 lifecycle error paths, real function texts on the host: one firmware semaphore for all core inits (OEM 0x10850 allocates one
# each time), a misc device is unregistered at most once and only when it is registered, a refused core activate leaves
# no clock on (OEM: clocks first), a failed kthread_run leaves no firmware interrupt programmed.
import sys
from t30_host_model import KSTUB, fn, main

NAMES = ("init_semaphore", "tx_isp_t30_misc_unregister", "ispcore_activate_module")
SRC = KSTUB + r"""
struct semaphore { int n; }; static void sema_init(struct semaphore *s, int n) { s->n = n; }
static int kmallocs; static void *kmalloc(size_t n, int g) { kmallocs++; return malloc(n); }
struct miscdevice { int minor; struct list_head list; }; static int unregs;
static int private_misc_deregister(struct miscdevice *m) { if (list_empty(&m->list)) bad++; list_del(&m->list); unregs++; return 0; }
struct clk { int on; }; static struct clk ck[2]; static int isp_clk, events;
static long private_clk_get_rate(struct clk *c) { return 1; } static void private_clk_set_rate(struct clk *c, long r) {} static void private_clk_enable(struct clk *c) { c->on++; }
enum { TX_ISP_T30_MODULE_SLAKE = 1, TX_ISP_T30_MODULE_ACTIVATE, TX_ISP_T30_TUNING_EVENT_ACTIVATE };
struct tx_isp_t30_module { const char *name; struct tx_isp_t30_module *submods[4]; };
struct tx_isp_t30_subdev; struct tx_isp_t30_subdev_internal_ops { int (*activate_module)(struct tx_isp_t30_subdev *); }; struct tx_isp_t30_subdev_ops { struct tx_isp_t30_subdev_internal_ops *internal; };
struct tx_isp_t30_subdev { struct tx_isp_t30_module module; int irqdev[3]; struct clk **clks; unsigned clk_num; struct tx_isp_t30_subdev_ops *ops; void *dev_priv; };
struct tx_isp_t30_subdev_pad { u8 type; }; struct tx_isp_t30_core_output_channel { int state; struct tx_isp_t30_subdev_pad *pad; };
struct tx_isp_t30_tuning_open_view { int (*notify)(void *, int, int); };
struct tx_isp_t30_core_video_view { struct tx_isp_t30_subdev sd; struct tx_isp_t30_core_output_channel *channels; int num_channels, state; struct tx_isp_t30_tuning_open_view *tuning; };
#define tx_isp_t30_core_tuning_view tx_isp_t30_core_video_view
static int notify(void *t, int e, int a) { events++; return 0; }
static u32 apical_downscaler_lut[4]; static int APICAL_WRITE_32(u32 a, u32 v) { return 0; }
#define isp_printf(...) 0
@@
int main(void)
{
	static struct tx_isp_t30_core_video_view core; static struct tx_isp_t30_core_output_channel ch[3]; static struct clk *clks[2] = { &ck[0], &ck[1] }; static struct tx_isp_t30_tuning_open_view tun = { notify };
	static struct list_head misc_list = { &misc_list, &misc_list }; static struct miscdevice never, reg, failed; static struct semaphore *slot; int i, r;
	for (i = 0; i < 1000; i++) { slot = NULL; init_semaphore((uintptr_t)&slot); if (!slot || slot->n != 1) { bad++; break; } slot->n = 0; }
	CK(!kmallocs, "%d allocations in 1000 core inits", kmallocs);
	tx_isp_t30_misc_unregister(&never); CK(!unregs, "never registered node unregistered");
	INIT_LIST_HEAD(&failed.list); tx_isp_t30_misc_unregister(&failed); CK(!unregs, "failed registration unregistered");
	list_add_tail(&reg.list, &misc_list); tx_isp_t30_misc_unregister(&reg); tx_isp_t30_misc_unregister(&reg);
	CK(unregs == 1 && list_empty(&misc_list), "registered node unregistered %d times", unregs);
	core.sd.dev_priv = &core; core.sd.clks = clks; core.sd.clk_num = 2; core.channels = ch; core.num_channels = 3; core.tuning = &tun;
	core.state = ch[0].state = ch[1].state = 1; ch[2].state = 3; r = ispcore_activate_module(&core.sd);
	CK(r == -1 && !ck[0].on && !ck[1].on && ch[0].state == 1 && ch[1].state == 1 && !events, "refused activate: r %d clocks %d channel 0 state %d", r, ck[0].on, ch[0].state);
	ch[2].state = 1; r = ispcore_activate_module(&core.sd);
	CK(r == 0 && ck[0].on == 1 && ck[1].on == 1 && ch[0].state == 2 && ch[2].state == 2 && events == 1, "activate: r %d clocks %d", r, ck[0].on);
	return !!bad;
}
"""
N = "t30_lifecycle_2071_host"


def src_ok(init, deinit, graph):
	k = init[init.find("kthread_run failed"):]
	return 0 < k.find("system_program_interrupt_event(index, 0);") < k.find("return -EINVAL;") and \
		all("tx_isp_t30_misc_unregister(" in t and "private_misc_deregister(" not in t for t in (deinit, graph))


a = [fn(x) for x in ("ispcore_core_ops_init", "tx_isp_subdev_deinit", "tx_isp_create_graph_and_nodes")]
if not src_ok(*a):
	sys.exit(N + ": FAIL (kthread undo / misc unregister)")
for i, o, n in ((0, "system_program_interrupt_event(index, 0);", ";"), (1, "tx_isp_t30_misc_unregister(", "private_misc_deregister("), (2, "tx_isp_t30_misc_unregister(", "private_misc_deregister(")):
	if src_ok(*[t.replace(o, n) if j == i else t for j, t in enumerate(a)]):
		sys.exit(N + ": source mutant survived: " + o)
main(N, lambda t: SRC.replace("@@", t), "\n".join(fn(x) for x in NAMES), [
	("semaphore per init (OEM)", "sema_init(&sem, 1);\n    *(struct semaphore **)ctx = &sem;", "{ struct semaphore *p = kmalloc(sizeof(*p), 0); sema_init(p, 1); *(struct semaphore **)ctx = p; }"),
	("never registered node", "!misc->list.next || ", "0 && "),
	("second unregister", "INIT_LIST_HEAD(&misc->list);", ""),
	("clocks before the test (OEM)", "if (core->state != TX_ISP_T30_MODULE_SLAKE)\n\t\treturn 0;", "if (core->state != TX_ISP_T30_MODULE_SLAKE)\n\t\treturn 0;\n\tprivate_clk_enable(sd->clks[0]);"),
	("channels not activated", "core->channels[i].state = TX_ISP_T30_MODULE_ACTIVATE;", ";"),
])
