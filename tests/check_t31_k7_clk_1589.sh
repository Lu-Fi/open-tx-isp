#!/bin/sh
# openimp #1589: T31 on Linux 7.x (source guard + mutations).
#  - a 7.x kernel without CONFIG_VIDEO_DEV builds without the V4L2 sensor bridge
#    (sensors from sensor-src, tx_isp_v4l2_sensor.h stubs);
#  - the vendor clock names the sensor sources ask for with a bare clk_get(NULL, ..)
#    are clkdev entries made from the ISP / CSI device tree nodes by clock-names,
#    like the SDK's 7.x T31 port (7.x/isp/t31/tx-isp-abi.c), registered in
#    tx_isp_init and dropped in tx_isp_exit;
#  - every vendor private_clk_set_rate site goes through tx_isp_clk_set_rate, and
#    private_clk_set_rate rounds the rate on 7.x only (3.10 ko byte-identical).
# --mutate: every mutant must fail.
set -eu
cd "$(dirname "$0")"
D=../driver/t31
[ "${1:-}" = "--mutate" ] && MUT=1 || MUT=0
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT

check() {	# $1 = driver dir
	python3 - "$1" <<'PY'
import re, sys
d = sys.argv[1]
def rd(f):
    return open('%s/%s' % (d, f)).read()
def nc(s):
    return re.sub(r'/\*.*?\*/', '', re.sub(r'//[^\n]*', '', s), flags=re.S)
err = []
kb = rd('Kbuild')
m = re.search(r'ifneq \(\$\(CONFIG_VIDEO_DEV\),\)\n(.*?)\nendif', kb, re.S)
if not m or 'tx_isp_v4l2_sensor.o' not in m.group(1) or '-DTX_ISP_T31_V4L2_SENSOR' not in m.group(1):
    err.append('Kbuild: the V4L2 sensor bridge is not guarded by CONFIG_VIDEO_DEV')
if kb.count('tx_isp_v4l2_sensor.o') != 1:
    err.append('Kbuild: tx_isp_v4l2_sensor.o listed outside the CONFIG_VIDEO_DEV block')
h = rd('tx_isp_v4l2_sensor.h')
if not re.search(r'#ifdef TX_ISP_T31_V4L2_SENSOR.*#else.*static inline struct tx_isp_subdev \*\s*\ntx_isp_v4l2_sensor_get', h, re.S):
    err.append('tx_isp_v4l2_sensor.h: no stubs for a kernel without the V4L2 core')
core = nc(rd('tx_isp_core.c'))
tab = re.search(r'tx_isp_dt_clk_aliases\[\] = \{(.*?)\};', core, re.S)
want = [('cgu_isp', 'ingenic,t31-isp', 'isp'), ('isp', 'ingenic,t31-isp', 'isp'),
        ('cgu_cim', 'ingenic,t31-isp', 'cim'), ('csi', 'ingenic,t31-csi', 'csi')]
got = re.findall(r'\{\s*"([^"]+)",\s*"([^"]+)",\s*"([^"]+)"\s*\}', tab.group(1)) if tab else []
if got != want:
    err.append('tx_isp_core.c: DT clock alias table %r != %r' % (got, want))
reg = re.search(r'void tx_isp_clk_aliases_register\(void\)\n\{(.*?)\n\}\n', core, re.S)
if not reg or not re.search(r'of_find_compatible_node\(NULL, NULL, tx_isp_dt_clk_aliases\[i\]\.compat\)', reg.group(1)) \
        or not re.search(r'of_clk_get_by_name\(np, tx_isp_dt_clk_aliases\[i\]\.clock_name\)', reg.group(1)) \
        or 'clkdev_create(clk, tx_isp_dt_clk_aliases[i].alias, NULL)' not in reg.group(1):
    err.append('tx_isp_core.c: aliases are not made from the DT node clock-names')
if reg and re.search(r'clk_get\(NULL, tx_isp_clk_aliases', reg.group(1)):
    err.append('tx_isp_core.c: aliases made from global mainline clock names')
sr = re.search(r'int private_clk_set_rate\(struct clk \*clk, unsigned long rate\)\n\{(.*?)\n\}\n', core, re.S)
if not sr or not re.search(r'#if LINUX_VERSION_CODE >= KERNEL_VERSION\(5, 0, 0\).*clk_round_rate\(clk, rate\).*#endif\s*return clk_set_rate\(clk, rate\);', sr.group(1), re.S):
    err.append('tx_isp_core.c: private_clk_set_rate does not round on 7.x only')
for f in ('tx_isp_core.c', 'tx_isp_subdev.c', 'tx_isp_module.c'):
    s = nc(rd(f))
    if sr and f == 'tx_isp_core.c':
        s = s.replace(sr.group(0), '')
    if re.search(r'(?<![\w.>])clk_set_rate\(', s):
        err.append('%s: bare clk_set_rate() at a vendor private_clk_set_rate site' % f)
n = sum(len(re.findall(r'\btx_isp_clk_set_rate\(', nc(rd(f)))) for f in ('tx_isp_core.c', 'tx_isp_subdev.c', 'tx_isp_module.c'))
if n != 4:
    err.append('tx_isp_clk_set_rate used %d times, want 4' % n)
mod = nc(rd('tx_isp_module.c'))
ini = re.search(r'static int tx_isp_init\(void\)\n\{(.*?)\n\}\n', mod, re.S)
ext = re.search(r'static void tx_isp_exit\(void\)\n\{(.*?)\n\}\n', mod, re.S)
if not ini or ini.group(1).count('tx_isp_clk_aliases_register();') != 1:
    err.append('tx_isp_init does not register the clock aliases once')
else:
    after = ini.group(1).split('tx_isp_clk_aliases_register();', 1)[1]
    rets = len(re.findall(r'\breturn ret;', after))
    drops = after.count('tx_isp_clk_aliases_unregister();')
    if drops < 2 or rets - 1 > drops:
        err.append('tx_isp_init: an error return after the alias registration keeps the aliases')
if not ext or 'tx_isp_clk_aliases_unregister();' not in ext.group(1):
    err.append('tx_isp_exit does not drop the clock aliases')
comp = rd('include/tx_isp_kernel_compat.h')
if not re.search(r'#if LINUX_VERSION_CODE >= KERNEL_VERSION\(5, 0, 0\)\n#define tx_isp_clk_set_rate\(clk, rate\)\tprivate_clk_set_rate\(\(clk\), \(rate\)\)\n#else\n#define tx_isp_clk_set_rate\(clk, rate\)\tclk_set_rate\(\(clk\), \(rate\)\)', comp):
    err.append('tx_isp_kernel_compat.h: tx_isp_clk_set_rate is not plain clk_set_rate on 3.10')
if err:
    print('\n'.join('FAIL: ' + e for e in err)); sys.exit(1)
PY
}

if [ $MUT = 0 ]; then
	check $D
	echo "check_t31_k7_clk_1589: OK"
	exit 0
fi
check $D > /dev/null
k=0; n=0
mutant() {	# $1 = file, $2 = sed script
	n=$((n + 1))
	rm -rf "$T/d"; cp -r $D "$T/d"
	sed -i "$2" "$T/d/$1"
	cmp -s "$D/$1" "$T/d/$1" && { echo "FAIL: mutant $n does not apply ($1: $2)"; exit 1; }
	if check "$T/d" > /dev/null 2>&1; then echo "FAIL: mutant $n survived ($1: $2)"; exit 1; fi
	k=$((k + 1))
}
mutant Kbuild 's/^ifneq (\$(CONFIG_VIDEO_DEV),)$/ifeq (y,y)/'
mutant tx_isp_v4l2_sensor.h '/^#else$/,/^#endif/d'
mutant tx_isp_core.c 's/of_clk_get_by_name(np, tx_isp_dt_clk_aliases\[i\].clock_name)/clk_get(NULL, tx_isp_clk_aliases[i].mainline)/'
mutant tx_isp_core.c 's/{ "cgu_cim", "ingenic,t31-isp", "cim" },//'
mutant tx_isp_core.c 's/long rounded = clk_round_rate(clk, rate);/long rounded = rate;/'
mutant tx_isp_subdev.c 's/result = tx_isp_clk_set_rate(clk, clk_rate);/result = clk_set_rate(clk, clk_rate);/'
mutant tx_isp_module.c '0,/^            tx_isp_clk_aliases_unregister();$/{/^            tx_isp_clk_aliases_unregister();$/d}'
mutant tx_isp_module.c 's/^    tx_isp_clk_aliases_register();$//'
mutant include/tx_isp_kernel_compat.h 's/^#define tx_isp_clk_set_rate(clk, rate)\tclk_set_rate((clk), (rate))$/#define tx_isp_clk_set_rate(clk, rate)\tprivate_clk_set_rate((clk), (rate))/'
echo "check_t31_k7_clk_1589: $k/$n mutations killed"
