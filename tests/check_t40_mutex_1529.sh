#!/bin/sh
# check_t40_mutex_1529.sh [--mutate] [driver/t40]   (Lu-Fi/openimp #1529)
# Source guard: the T40 private_mutex_lock/unlock wrappers tail-call mutex_lock/mutex_unlock like the stock
# tx-isp-t40.ko (0x404/0x414 jr t9), every caller passes the stock mutex object (vic +644, vin +296,
# frame channel +724, ADR main = t40_adr_lock), tx_isp_vic_slake_subdev scans the three slots (stock 0x2ee8), and
# private_i2c_put_adapter / try_module_get / module_put / do_gettimeofday forward their argument.
# --mutate: each check must also fail on a one-line mutation of the source.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t40}
f=$d/tx_isp_t40_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t40]" >&2; exit 2; }
run() { # $1 = source file
	python3 - "$1" <<'PY'
import re, sys
s = open(sys.argv[1]).read()
bad = 0
def body(name):
    m = re.search(r'^[^\n;]*\b' + name + r'\([^;{]*\)[^\n;{]*\n\{\n(.*?)\n\}\n', s, re.S | re.M)
    return m.group(1) if m else None
def need(name, pat, n, why):
    global bad
    b = body(name)
    if b is None or len(re.findall(pat, b)) != n:
        print('check_t40_mutex_1529: %s: %s' % (name, why)); bad = 1
need('private_mutex_lock', r'\bmutex_lock\(lock\);', 1, 'must call mutex_lock(lock)')
need('private_mutex_unlock', r'\bmutex_unlock\(lock\);', 1, 'must call mutex_unlock(lock)')
if re.search(r'\bprivate_mutex_(lock|unlock)\(\s*\)', s):
    print('check_t40_mutex_1529: private_mutex_lock/unlock called without the mutex'); bad = 1
if re.search(r'private_mutex_(lock|unlock)\(void\)', s):
    print('check_t40_mutex_1529: argument-less private_mutex prototype'); bad = 1
V = r'\(\(struct mutex \*\)\(\(char \*\)%s \+ %d\)\)'
for fn, obj, off in (('tx_isp_vic_activate_subdev', 'vic_dev', 644), ('tx_isp_vic_slake_subdev', 'vic_dev', 644),
                     ('tx_isp_vin_activate_subdev', 'vin', 296),
                     ('subdev_sensor_ops_enum_input', 'vin', 296)):
    need(fn, r'private_mutex_lock' + V % (obj, off), 1, 'must lock %s + %d' % (obj, off))
    need(fn, r'private_mutex_unlock' + V % (obj, off), 1, 'must unlock %s + %d' % (obj, off))
# subdev_sensor_ops_set_input is typed (#539): vin->lock is the +296 field of struct t40_vin_stream_dev (check_t40_vin_probe_1752.sh)
need('subdev_sensor_ops_set_input', r'private_mutex_lock\(\(struct mutex \*\)vin->lock\)', 1, 'must lock vin->lock')
need('subdev_sensor_ops_set_input', r'private_mutex_unlock\(\(struct mutex \*\)vin->lock\)', 1, 'must unlock vin->lock')
need('frame_channel_open', r'private_mutex_lock' + V % ('channel', 724), 1, 'must lock channel + 724')
need('frame_channel_open', r'private_mutex_unlock' + V % ('channel', 724), 2, 'must unlock channel + 724 on both paths')
need('tisp_adr_main_deinit', r'private_mutex_lock\(&t40_adr_lock\)', 1, 'must lock the ADR main mutex')
need('tisp_adr_main_deinit', r'private_mutex_unlock\(&t40_adr_lock\)', 1, 'must unlock the ADR main mutex')
need('tx_isp_vic_slake_subdev', r'for \(i = 0; i < 3; i\+\+, state\+\+\)', 1, 'three slots (stock bne s1,3), not an endless scan')
need('tx_isp_vic_slake_subdev', r'arg\[1\] = i;', 1, 'slot index in the second argument word (stock sw s1,20(sp))')
for w, call in (('private_i2c_put_adapter', r'\bi2c_put_adapter\(adap\);'), ('private_try_module_get', r'return try_module_get\(mod\);'),
                ('private_module_put', r'\bmodule_put\(mod\);'), ('private_do_gettimeofday', r'\bdo_gettimeofday\(tv\);')):
    need(w, call, 1, 'must forward its argument (stock jr t9 tail call)')
need('__private_spin_lock_irqsave', r'spin_lock_irqsave\(\(spinlock_t \*\)\(uintptr_t\)lock_addr, flags\);\n\s*\*\(unsigned long \*\)flags_addr = flags;', 1, 'must lock and save the flags (stock 0x3c0)')
need('private_spin_unlock_irqrestore', r'spin_unlock_irqrestore\(\(spinlock_t \*\)lock_addr, \(unsigned long\)flags\);', 1, 'must unlock with the saved flags (stock 0x3ec)')
if re.search(r'\bprivate_spin_unlock_irqrestore\(\s*\)', s) or \
   re.search(r'\(\(uintptr_t \(\*\)\(uintptr_t\)\)\(uintptr_t\)private_spin_unlock_irqrestore\)', s):
    print('check_t40_mutex_1529: private_spin_unlock_irqrestore called without lock and flags'); bad = 1
if re.search(r'private_spin_unlock_irqrestore\)?\([^;\n]{0,160},\s*(\(uintptr_t\)\s*)?\(?0\)?\)', s):
    print('check_t40_mutex_1529: private_spin_unlock_irqrestore with constant flags'); bad = 1
if re.search(r'define T40_AE_UNLOCK\(l, f\) private_spin_unlock_irqrestore\(\)', s):
    print('check_t40_mutex_1529: T40_AE_UNLOCK drops lock and flags'); bad = 1
if re.search(r'^[a-z0-9_]+ tisp_adr_sec_deinit\(', s, re.M):
    print('check_t40_mutex_1529: tisp_adr_sec_deinit is callerless (stock 0x54648) and stays removed'); bad = 1
sys.exit(bad)
PY
}
fail=0
run "$f" || fail=1
if [ $mut = 1 ] && [ $fail = 0 ]; then
	t=$(mktemp)
	for m in 's/^    mutex_lock(lock);/    (void)lock;/' 's/^    mutex_unlock(lock);/    (void)lock;/' \
		's/private_mutex_lock((struct mutex \*)((char \*)vic_dev + 644)); \/\* OEM 0x1b34/private_mutex_lock((struct mutex *)((char *)vic_dev + 688)); \/* OEM 0x1b34/' \
		's/^    private_mutex_lock((struct mutex \*)vin->lock);$/    private_mutex_lock((struct mutex *)\&vin->sensors);/' \
		's/private_mutex_unlock((struct mutex \*)((char \*)vin + 296));$/private_mutex_unlock();/' \
		's/private_mutex_lock((struct mutex \*)((char \*)channel + 724))/private_mutex_lock((struct mutex *)((char *)channel + 720))/' \
		's/private_mutex_lock(&t40_adr_lock)/private_mutex_lock((struct mutex *)\&isp_memopt)/' \
		's/for (i = 0; i < 3; i++, state++)/for (i = 0; ; i++, state++)/' 's/arg\[1\] = i;/arg[1] = 0;/' \
		's/i2c_put_adapter(adap);/i2c_put_adapter(NULL);/' 's/return try_module_get(mod);/return try_module_get(NULL);/' \
		's/^    module_put(mod);/    module_put(NULL);/' 's/do_gettimeofday(tv);/do_gettimeofday(\&t40_tv_frame_end[0]);/' \
		's/^    spin_lock_irqsave((spinlock_t \*)(uintptr_t)lock_addr, flags);/    flags = 0;/' 's/^    spin_unlock_irqrestore((spinlock_t \*)lock_addr, (unsigned long)flags);/    (void)flags;/' \
		'0,/private_spin_unlock_irqrestore((uintptr_t)(&queue->lock), (uintptr_t)(flags));/s//private_spin_unlock_irqrestore();/' \
		'0,/private_spin_unlock_irqrestore(sd_lock, sd_flags);/s//private_spin_unlock_irqrestore(sd_lock, 0);/' \
		's/^int32_t tisp_adr_main_deinit(void)$/int32_t tisp_adr_sec_deinit(void) { return 0; }\nint32_t tisp_adr_main_deinit(void)/'; do
		sed "$m" "$f" > "$t"
		if cmp -s "$f" "$t"; then echo "check_t40_mutex_1529: mutation did not apply: $m"; fail=1
		elif run "$t" >/dev/null 2>&1; then echo "check_t40_mutex_1529: mutant survived: $m"; fail=1; fi
	done
	rm -f "$t"
fi
[ $fail = 0 ] && echo "check_t40_mutex_1529: OK"
exit $fail
