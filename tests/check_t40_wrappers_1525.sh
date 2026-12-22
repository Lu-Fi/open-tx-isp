#!/bin/sh
# check_t40_wrappers_1525.sh [--mutate] [driver/t40]   (Lu-Fi/openimp #1525 #1526 #1527 #1529)
# Source guard: the T40 private_* tail-call wrappers and the tisp_* AE stubs forward to their targets like the stock
# tx-isp-t40.ko (jr t9 to i2c_new_device / i2c_unregister_device / __mutex_init / __init_waitqueue_head /
# tisp_ae_get_tgain / tisp_ae_api_{set,get}_step), and the probe callers pass the objects.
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
    m = re.search(r'^[^\n;]*\b' + name + r'\([^;{]*\)\n\{\n(.*?)\n\}\n', s, re.S | re.M)
    return m.group(1) if m else None
def need(name, pat, why):
    global bad
    b = body(name)
    if b is None or not re.search(pat, b, re.S):
        print('check_t40_wrappers_1525: %s: %s' % (name, why)); bad = 1
need('private_i2c_new_device', r'i2c_new_device\(', 'must call i2c_new_device')
need('private_i2c_unregister_device', r'i2c_unregister_device\(', 'must call i2c_unregister_device')
need('private_raw_mutex_init', r'__mutex_init\(lock, name, key\)', 'must call __mutex_init with its arguments')
need('private_init_waitqueue_head', r'__init_waitqueue_head\(q,', 'must init the queue it is given')
need('tisp_get_ae_tgain', r'return tisp_ae_get_tgain\(a0,', 'must forward to tisp_ae_get_tgain')
need('tisp_s_ae_step', r'return tisp_ae_api_set_step\(a0,', 'must forward to tisp_ae_api_set_step')
need('tisp_g_ae_step', r'return tisp_ae_api_get_step\(a0,', 'must forward to tisp_ae_api_get_step')
need('tisp_ae_get_tgain', r'ch \? tisp_ae_sec_ctrls_storage : tisp_ae_main_ctrls_storage[^\n]*\n[^\n]*\n[^\n]*\*out = c\[10\]', 'tgain = ctrls word 10 of the channel')
need('tisp_ae_api_set_step', r'st\[0\] = in\[0\];.*st\[1\] = in\[1\];', 'both step halfwords')
need('tisp_ae_api_get_step', r'out\[0\] = st\[0\];.*out\[1\] = st\[1\];', 'both step halfwords')
need('func_gauss_local', r't40_adr_gauss_local\(arg1, t40_adr_gauss_old, \(const int16_t \*\)prm\);', '#1527: must compute the weights (stock 0x56fd0), not return 0')
# openimp #1529: the remaining private_* wrappers forward their arguments like the stock tail jumps (ko 0x8d4..0xa6c)
need('private_kthread_run', r'return task;', '#1529: must return the task like kthread_run (stock 0x8d4)')
need('private_kthread_stop', r'return kthread_stop\(k\);', '#1529: must stop the task it is given')
need('private_misc_register', r'return misc_register\(misc\);', '#1529: must register the device it is given')
need('private_misc_deregister', r'misc_deregister\(misc\);', '#1529: must deregister the device it is given')
need('private_single_open_size', r'return single_open_size\(file, show, data, size\);', '#1529: must forward its arguments')
need('private_simple_strtoull', r'return simple_strtoull\(cp, endp, base\);', '#1529: must forward its arguments')
need('private_vfs_write', r'return vfs_write\(file, buf, count, pos\);', '#1529: must forward its arguments')
b = body('ispcore_core_ops_init')
if b is None or 'private_kthread_run(input ? isp_fw_process1 : isp_fw_process, NULL, input ? LC173 : LC171)' not in b:   # readable C since openimp #539
    print('check_t40_wrappers_1525: ispcore_core_ops_init must start isp_fw_process / isp_fw_process1 (#1529, not the lift-source addresses)'); bad = 1
b = body('tx_isp_frame_chan_misc_register')
if b is None or 'private_misc_register((struct miscdevice *)node);' not in b:
    print('check_t40_wrappers_1525: tx_isp_frame_chan_misc_register must pass its node (#1529)'); bad = 1
for dead in ('tisp_adr_sec_init', 'subsection_up'):
    if re.search(r'^[a-z0-9_]+ ' + dead + r'\(', s, re.M):
        print('check_t40_wrappers_1525: %s is callerless (stock 0x57c44 / 0x5a2d0) and stays removed' % dead); bad = 1
# no argument-less call of the init wrappers (a0 would be whatever the register holds)
for w in ('private_raw_mutex_init', 'private_init_waitqueue_head'):
    if re.search(r'\b' + w + r'\(\s*\)\s*;', s):
        print('check_t40_wrappers_1525: %s() called without arguments' % w); bad = 1
b = body('tx_isp_fs_probe')
if b is None or not re.search(r'private_init_waitqueue_head\(\(wait_queue_head_t \*\)\(s0_1->vb2_queue \+ 0x20c\)\)', b) \
   or len(re.findall(r'private_raw_mutex_init\(', b)) != 2:
    print('check_t40_wrappers_1525: tx_isp_fs_probe must pass queue+0x20c and both mutexes'); bad = 1
sys.exit(bad)
PY
}
fail=0
run "$f" || fail=1
if [ $mut = 1 ] && [ $fail = 0 ]; then
	t=$(mktemp)
	for m in 's/__mutex_init(lock, name, key)/(void)0/' 's/__init_waitqueue_head(q,/(void)(q,/' \
		's/return tisp_ae_get_tgain(a0,/return 0 + (a0,/' 's/return tisp_ae_api_set_step(a0,/return 0 + (a0,/' \
		's/return tisp_ae_api_get_step(a0,/return 0 + (a0,/' 's/\*out = c\[10\];/*out = c[9];/' \
		's/st\[1\] = in\[1\];/st[1] = in[0];/' 's/i2c_unregister_device((struct i2c_client \*)client);/(void)client;/' \
		's/return (int32_t)(uintptr_t)i2c_new_device(.*/return 0;/' \
		's/t40_adr_gauss_local(arg1, t40_adr_gauss_old,/(void)(arg1, t40_adr_gauss_old,/' 's/^int32_t tisp_lsc_deinit(/int32_t tisp_adr_sec_init(uint32_t a, uint32_t b) { return 0; }\nint32_t tisp_lsc_deinit(/' 's/private_init_waitqueue_head((wait_queue_head_t \*)(s0_1->vb2_queue + 0x20c));/private_init_waitqueue_head();/' \
		's/^    return task;$/    return 0;/' 's/return kthread_stop(k);/return 0;/' 's/return misc_register(misc);/return 0;/' \
		's/^    misc_deregister(misc);/    (void)misc;/' 's/return single_open_size(file, show, data, size);/return single_open_size(NULL, NULL, NULL, 0);/' \
		's/return simple_strtoull(cp, endp, base);/return 0;/' 's/return vfs_write(file, buf, count, pos);/return 0;/' \
		's/private_kthread_run(input ? isp_fw_process1 : isp_fw_process, NULL,/private_kthread_run((void *)(458752 + 24860), NULL,/' 's/private_misc_register((struct miscdevice \*)node);/private_misc_register(NULL);/'; do
		sed "$m" "$f" > "$t"
		if cmp -s "$f" "$t"; then echo "check_t40_wrappers_1525: mutation did not apply: $m"; fail=1
		elif run "$t" >/dev/null 2>&1; then echo "check_t40_wrappers_1525: mutant survived: $m"; fail=1; fi
	done
	rm -f "$t"
fi
[ $fail = 0 ] && echo "check_t40_wrappers_1525: ok"
exit $fail
