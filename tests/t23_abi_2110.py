#!/usr/bin/env python3
"""openimp #2110 / #2082: the T23 module has the parameter permissions and the exports of the stock module
(tx-isp-t23.ko 8237acb1: __param words 0x..0124, __ksymtab), and the sensor registry reads the bus number
where the kernel has it.  usage: t23_abi_2110.py [--mutate]"""
import os, re, subprocess, sys, tempfile
D = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'driver', 't23')
RD = lambda f: open(os.path.join(D, f)).read()
STOCK_PARAMS = '''isp_day_night_switch_drop_frame_num isp_ch1_dequeue_delay_time isp_ch0_pre_dequeue_valid_lines
isp_ch0_pre_dequeue_interrupt_process isp_ch0_pre_dequeue_time isp_clka isp_clk clka_name clk_name print_level'''.split()
STOCK_NAMED = 'ivdc_threshold_line ivdc_mem_line direct_mode isp_memopt'.split()
# without tx_isp_init / tx_isp_exit: module init and exit, nothing a sensor module can call
STOCK_EXPORTS = '''isp_printf private_capable private_clk_disable private_clk_enable private_clk_put private_clk_set_rate
private_driver_get_interface private_gpio_direction_output private_gpio_free private_gpio_request private_i2c_add_driver
private_i2c_del_driver private_i2c_get_clientdata private_i2c_set_clientdata private_i2c_transfer private_jzgpio_set_func
private_log2_fixed_to_fixed private_log2_int_to_fixed private_math_exp2 private_msleep tisp_log2_fixed_to_fixed
tisp_math_exp2 tx_isp_subdev_deinit tx_isp_subdev_init'''.split()
C = r'''
#include <stdio.h>
#include <stdint.h>
typedef uint32_t u32; typedef int32_t s32; typedef uint8_t u8; typedef int64_t s64; typedef uint64_t u64;
#define _LINUX_TYPES_H
s32 isp_printf(u32 l, const char *f, ...) { (void)l; (void)f; return 0; }
@MATH@
/* stock 0xa080 private_log2_int_to_fixed, instruction by instruction */
static u32 v_int(u32 a0, u32 a1, u32 a2)
{
	u32 v0, v1, frac = 0, n;

	if (!a0)
		return 0;
	a1 &= 0xff; a2 &= 0xff;
	v0 = 31 - __builtin_clz(a0);
	v1 = v0 < 16 ? a0 << (15 - v0) : a0 >> (v0 - 15);
	for (n = 0; (s32)n < (s32)a1; n++) {
		v1 *= v1;
		frac <<= 1;
		if ((s32)v1 < 0) { frac++; v1 >>= 16; } else v1 >>= 15;
	}
	v0 = (v0 << (a1 & 31)) + frac;
	return (v0 << (a2 & 31)) | ((v1 & 0x7fff) >> ((15 - a2) & 31));
}
int main(void)
{
	static const u32 e[] = { 0, 1, 2, 3, 0x7fff, 0x8000, 0xffff, 0x10000, 0x12345678, 0x7fffffff, 0x80000000, 0xffffffff };
	u32 i, p, x = 1, bad = 0;

	for (i = 0; i < 20000; i++) {
		u32 v = i < 12 ? e[i] : (x = x * 1103515245 + 12345) >> (i % 28);
		for (p = 0; p <= 16; p += 1 + i % 5) {
			u32 q = i % 17;
			bad += (u32)private_log2_int_to_fixed(v, p, i % 15) != v_int(v, p, i % 15);
			bad += (u32)private_log2_fixed_to_fixed(v, q, p) != v_int(v, p, 0) - (q << p);
		}
	}
	return bad != 0;
}
'''


def check(core, math, sinfo):
    err = []
    for p in STOCK_PARAMS:
        if not re.search(r'^module_param\(%s, \w+, 0444\);' % p, core, re.M):
            err.append('parameter %s is not 0444' % p)
    for p in STOCK_NAMED:
        if not re.search(r'^module_param_named\(%s, \w+, int, 0444\);' % p, core, re.M):
            err.append('parameter %s is not 0444' % p)
    exp = set(re.findall(r'^EXPORT_SYMBOL\((\w+)\);', core + math, re.M))
    err += ['not exported: ' + e for e in STOCK_EXPORTS if e not in exp]
    if '.adapter_nr_offset = offsetof(struct i2c_adapter, nr)' not in sinfo:
        err.append('sinfo: adapter number is not read from i2c_adapter.nr')
    body = re.sub(r'#include <linux/types.h>|extern s32 isp_printf[^;]*;', '', math)
    with tempfile.TemporaryDirectory() as t:
        open(t + '/t.c', 'w').write(C.replace('@MATH@', body))
        r = subprocess.run(['gcc', '-w', '-O1', '-I', D, '-o', t + '/t', t + '/t.c'], capture_output=True, text=True)
        if r.returncode:
            err.append('host build: ' + r.stderr[:600])
        elif subprocess.run([t + '/t'], timeout=60).returncode:
            err.append('private_log2_* differ from stock 0xa080 / 0xa130')
    return err


src = [RD('tx_isp_t23_core.c'), RD('tx_isp_t23_math.c'), RD('tx_isp_t23_sinfo.c')]
e = check(*src)
if e:
    print('\n'.join('t23_abi_2110: ' + x for x in e)); sys.exit(1)
if '--mutate' in sys.argv:
    M = [(0, 'module_param(isp_clk, int, 0444);', 'module_param(isp_clk, int, 0);'),
         (0, 'EXPORT_SYMBOL(tisp_math_exp2);', ''), (0, 'EXPORT_SYMBOL(private_jzgpio_set_func);', ''),
         (1, 'return tisp_log2_int_to_fixed(value, precision, output_shift);', 'return tisp_log2_int_to_fixed(value, output_shift, precision);'),
         (1, 'return tisp_log2_fixed_to_fixed(value, (u32)input_precision,\n\t\t\t\t\t(u8)output_precision);', 'return tisp_log2_fixed_to_fixed(value, 0, (u8)output_precision);'),
         (2, 'offsetof(struct i2c_adapter, nr)', '0x190')]
    for i, a, b in M:
        m = list(src); assert a in m[i], a
        m[i] = m[i].replace(a, b)
        if not check(*m):
            print('mutant survived: ' + a); sys.exit(1)
    print('t23_abi_2110: %d mutants die' % len(M))
print('t23_abi_2110: ok')
