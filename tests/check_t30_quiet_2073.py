#!/usr/bin/env python3
# check_t30_quiet_2073.py   (Lu-Fi/openimp #2073)
# No default-level print in the T30 interrupt / per-call paths and no kernel address in a format ioctl result.  The interrupt
# side is found by a call graph from the handlers (direct calls inside tx_isp_t30_recovered.c); errors (pr_err / pr_warn /
# isp_printf / WARN) are allowed.  Mutants: an info print put back into an interrupt or ioctl function, a format priv kept.
import re, sys
from t30_host_model import F30

ROOTS = ("iridix_fsm_process_interrupt", "tx_isp_t30_dispatch_firmware_irqs", "tx_isp_t30_simple_ae_update", "tx_isp_t30_simple_awb_update",
	"tx_isp_t30_vic_interrupt", "ldc_core_interrupt_service_routine", "tx_isp_t30_core_direct_irq", "tx_isp_t30_frame_buffer_done",
	"tx_isp_unlocked_ioctl", "tx_isp_t30_sensor_ioctl", "tx_isp_t30_sensor_ioctl_walk", "frame_channel_unlocked_ioctl",
	"tx_isp_t30_frame_channel_set_format_kern", "tx_isp_t30_mscaler_set_format", "color_matrix_initialize")
INFO = re.compile(r"\bpr_info(_ratelimited)?\(|\bprintk\(\s*(KERN_INFO|KERN_NOTICE|\")")
# one line per stream start / per user mistake, not per frame or per good call
OK = ("video link %u configured", "qbuf ABI type", "qbuf data vb", "VIC failed to config DVP", "AWB normalise")


def funcs(t):
	out = {}
	for m in re.finditer(r"^(?:[A-Za-z][^\n;={}]*\*\n|[A-Za-z][^\n;={}]*\b)(\w+)\([^;{}]*\)\n\{\n.*?^\}\n", t, re.M | re.S):
		out[m.group(1)] = re.sub(r"/\*.*?\*/", "", m.group(0), flags=re.S)
	return out


def check(t):
	f = funcs(t); seen = set(); todo = list(ROOTS); err = [r + " not found" for r in ROOTS if r not in f]
	while todo:
		n = todo.pop()
		if n in seen or n not in f:
			continue
		seen.add(n)
		if n in ROOTS[:8] or n not in ROOTS:	# follow the calls of the interrupt side only
			todo += [c for c in re.findall(r"\b(\w+)\(", f[n]) if c in f and "ioctl" not in c]
		for m in INFO.finditer(f[n]):
			line = f[n][m.start():m.start() + 160]
			if not any(o in line for o in OK):
				err.append("%s: %s" % (n, line.split("\n")[0]))
	for n in ("set_format", "get_format", "set_format_5c", "get_format_5c"):
		b = f.get("tx_isp_t30_frame_channel_" + n, "")
		if not 0 < b.find("priv = 0;") < b.find("copy_to_user("):
			err.append(n + ": kernel address in priv")
	return err, len(seen)


t = open(F30).read()
err, n = check(t)
if err:
	print("\n".join(err[:12])); sys.exit("check_t30_quiet_2073: FAIL (%d)" % len(err))
mut = [("pr_debug(\"tx-isp-t30: iridix trace", "pr_info(\"tx-isp-t30: iridix trace"), ("pr_debug(\"tx-isp-t30: calibrated AE mean", "pr_info(\"tx-isp-t30: calibrated AE mean"),
	("pr_debug(\"tx-isp-t30: ioctl cmd", "printk(KERN_INFO \"tx-isp-t30: ioctl cmd"), ("	fmt.pix.priv = 0;", "	;"), ("	wire.priv = 0;", "	;")]
for a, b in mut:
	if a not in t or not check(t.replace(a, b))[0]:
		sys.exit("check_t30_quiet_2073: mutant survived: " + a)
print("check_t30_quiet_2073: PASS (%d functions, %d/%d mutants fail)" % (n, len(mut), len(mut)))
