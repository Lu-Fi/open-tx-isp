#!/bin/sh
# check_t40_vic_layout_1535.sh [--mutate] [driver/t40]   (Lu-Fi/openimp #1535 T40 VIC device layout)
# Source guard against stock tx-isp-t40.ko (audit/delift/vendor-ko, md5 b311092b), tx_isp_vic_probe+0x130..0x1ac:
#  spin_lock_init(+640), sw 1 -> 612/616/620 (run state), sw 1 -> 788 (dual-control mirror), sw 4 -> 588/592/596
#  (VIC -> ISP selector), sw 0 -> 792/808.  vic_sensor_ops_sync_sensor_attr sets +564+ch*4 = 1, tx_isp_vic_index_cal
#  stores the selector at +588 and the mux word at +624, tx_isp_vic_start reads +624..+632 and +788,
#  isp_vic_interrupt_service_routine increments +764.  REGTRACE_VIC_MDMA_* are register offsets and stay.
# With T40_OEM_KO and a mipsel objdump (T40_CC / T40_KBUILD_CMD, host defaults: oracle_local_defaults.sh) the probe
# stores are also re-read from the stock binary; elsewhere that part is skipped.
# --mutate: reverted pieces must fail the check.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t40}
f=$d/tx_isp_t40_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t40]" >&2; exit 2; }
run() {
	python3 - "$1" <<'EOF'
import re,sys
src=open(sys.argv[1]).read(); bad=0
def fail(msg):
    global bad; bad=1; print("FAIL:", msg)
def body(name):
    m=re.search(r'^[a-zA-Z][\w \*]*\b%s\([^;{]*\)\s*\n\{' % name, src, re.M)
    if not m: return ''
    return src[m.end():src.index('\n}\n', m.end())]
m=re.search(r'struct t40_vic_device \{(.*?)\n\};\n(.*?)"t40_vic_device layout \(OEM\)"\);', src, re.S)
if not m: fail("struct t40_vic_device / layout assert missing"); sys.exit(1)
st, asrt = m.group(1), m.group(2)
for fld, off in (("sync_flag",564),("selector",588),("run_state",612),("mux",624),("lock",640),("isr_count",764),
                 ("dual_ctrl_mirror",788),("mdma_ctrl",792),("mdma_stride_y",808)):
    if not re.search(r'offsetof\(struct t40_vic_device, %s\) == %d\b' % (fld, off), asrt):
        fail("layout assert %s == %d missing" % (fld, off))
if not re.search(r'sizeof\(struct t40_vic_device\) == 0x8a4\b', asrt): fail("layout assert sizeof == 0x8a4 (OEM kmalloc 2212) missing")
if not re.search(r'reserved_tail\[0x8a4 - 0x32c\]', st): fail("struct t40_vic_device does not end at 0x8a4")
for fld in ("selector","run_state","mux"):
    if not re.search(r'uint32_t %s\[T40_VIC_CHANNELS\];' % fld, st): fail("%s is not a 3-slot array" % fld)
if not re.search(r'#define T40_VIC_CHANNELS 3U', src): fail("T40_VIC_CHANNELS != 3")
for name, val in (("INDEX",0x24c),("CTRL_WORD",0x270),("DUAL_CTRL_MIRROR",0x314),("STATE",0x264),("MUTEX",0x284),
                  ("MDMA_CTRL",0x300),("MDMA_STRIDE_Y",0x310),("MDMA_STRIDE_UV",0x314),("MDMA_Y_BASE",0x318),
                  ("MDMA_KICK",0x370)):
    mm=re.search(r'#define REGTRACE_VIC_%s_OFFSET (0x[0-9a-f]+)U' % name, src)
    if not mm or int(mm.group(1),16)!=val: fail("REGTRACE_VIC_%s_OFFSET != 0x%x" % (name, val))
p=body('tx_isp_vic_probe')
for i in range(3):
    if not re.search(r'vic_dev->selector\[%d\] = 4;' % i, p): fail("probe: selector[%d] = 4 missing" % i)
    if not re.search(r'vic_dev->run_state\[%d\] = 1;' % i, p): fail("probe: run_state[%d] = 1 missing" % i)
if 'vic_dev->dual_ctrl_mirror = 1;' not in p: fail("probe: mirror = 1 missing")
if 'private_spin_lock_init((int32_t *)&vic_dev->lock)' not in p: fail("probe: spin_lock_init(lock) missing")
if 'vic_dev->sync_flag[source->channel] = 1;' not in body('vic_sensor_ops_sync_sensor_attr'): fail("sync_sensor_attr: sync_flag store missing")
if 'idx >= T40_VIC_CHANNELS' not in body('vic_core_s_stream'): fail("vic_core_s_stream: idx bound is not the 3 channel slots")
sys.exit(bad)
EOF
}
run "$f" || exit 1
. "$(dirname "$0")/oracle_local_defaults.sh"
CC=${T40_CC:-}
if [ -z "$CC" ] && [ -r "${T40_KBUILD_CMD:-}" ]; then
	CC=$(head -1 "$T40_KBUILD_CMD" | sed 's/^cmd_[^:]*:= //' | awk '{print $1}')
	[ -x "$CC" ] || CC=$(cd "$(dirname "$T40_KBUILD_CMD")/../../../.." && pwd)/per-package/open-tx-isp/host/bin/$(basename "$CC")
fi
OD=${CC%gcc}objdump
if [ -r "${T40_OEM_KO:-}" ] && [ -x "$OD" ]; then
	dis=$("$OD" -d --no-show-raw-insn "$T40_OEM_KO" | sed -n '/<tx_isp_vic_probe>:/,/<dump_isp_vic_frd_open>:/p')
	for w in 'li	a0,2212' 'li	a2,2212' 'a0,s0,640' 'sw	v1,612(s0)' 'sw	v1,788(s0)' 'sw	a0,588(s0)' 'sw	zero,792(s0)' 'sw	zero,808(s0)'; do
		printf '%s\n' "$dis" | grep -qF "$w" || { echo "FAIL: stock probe lacks '$w'"; exit 1; }
	done
	echo "stock probe stores confirmed"
else
	echo "stock probe re-read: SKIP (T40_OEM_KO / objdump missing)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1
fi
if [ $mut = 1 ]; then
	t=$(mktemp); n=0; k=0
	for s in 's/offsetof(struct t40_vic_device, run_state) == 612/offsetof(struct t40_vic_device, run_state) == 588/' \
		's/#define REGTRACE_VIC_STATE_OFFSET 0x264U/#define REGTRACE_VIC_STATE_OFFSET 0x24cU/' \
		's/#define REGTRACE_VIC_DUAL_CTRL_MIRROR_OFFSET 0x314U/#define REGTRACE_VIC_DUAL_CTRL_MIRROR_OFFSET 0x2fcU/' \
		's/#define REGTRACE_VIC_INDEX_OFFSET 0x24cU/#define REGTRACE_VIC_INDEX_OFFSET 0x234U/' \
		's/#define REGTRACE_VIC_CTRL_WORD_OFFSET 0x270U/#define REGTRACE_VIC_CTRL_WORD_OFFSET 0x258U/' \
		's/#define REGTRACE_VIC_MDMA_CTRL_OFFSET 0x300U/#define REGTRACE_VIC_MDMA_CTRL_OFFSET 0x318U/' \
		's/vic_dev->selector\[1\] = 4;/vic_dev->sync_flag[1] = 4;/' \
		's/vic_dev->dual_ctrl_mirror = 1;/vic_dev->isr_count = 1;/' \
		's/idx >= T40_VIC_CHANNELS/idx >= REGTRACE_MAX_IRQS_PER_DEVICE/' \
		's/reserved_tail\[0x8a4 - 0x32c\]/reserved_tail[0x800 - 0x32c]/' \
		's/sizeof(struct t40_vic_device) == 0x8a4/sizeof(struct t40_vic_device) == 0x800/' \
		's/uint32_t run_state\[T40_VIC_CHANNELS\];/uint32_t run_state[REGTRACE_MAX_IRQS_PER_DEVICE];/'; do
		n=$((n + 1)); sed "$s" "$f" > "$t"
		if cmp -s "$f" "$t"; then echo "mutant $n did not apply: $s"; rm -f "$t"; exit 1; fi
		run "$t" > /dev/null && { echo "mutant $n survived: $s"; rm -f "$t"; exit 1; }
		k=$((k + 1))
	done
	rm -f "$t"; echo "mutants: $k/$n killed"
fi
echo "check_t40_vic_layout_1535: ok"
