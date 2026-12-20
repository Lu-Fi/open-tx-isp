#!/bin/sh
# check_t40_gsm_locks_1562.sh [--mutate] [driver/t40/tx_isp_t40_recovered.c]   (Lu-Fi/openimp #1562)
# The GSM paths lock the vendor .bss objects (b311092b sec_gsm_slock_hist 0x5358 = the one tisp_gsm_sec_init
# initialises, main_gsm_slock_hist 0x535c), not stMainAwbInterOri + 0x6580/0x6584 as the lift did; the lock wrappers
# carry BUILD_BUG_ONs for the vendor lock sizes (spinlock 4, mutex 16 bytes).  --mutate: the old forms must fail.
H=$(cd "$(dirname "$0")" && pwd)
mut=0; [ "${1:-}" = --mutate ] && { mut=1; shift; }
F=${1:-$H/../driver/t40/tx_isp_t40_recovered.c}
check() {
	python3 - "$1" <<'PY'
import re, sys
s = open(sys.argv[1]).read()
bad = []
def body(name):
    m = re.search(r'^\S[^\n]*\b%s\([^)]*\)\n\{\n(.*?)\n\}\n' % name, s, re.M | re.S)
    return m.group(1) if m else ''
if re.search(r'stMainAwbInterOri\s*\+\s*0x658[04]', s) or 't40_gsm_locks' in s:
    bad.append('GSM lock addressed inside stMainAwbInterOri (vendor: .bss sec/main_gsm_slock_hist)')
init = body('tisp_gsm_sec_init')
if 'private_spin_lock_init(&sec_gsm_slock_hist)' not in init:
    bad.append('tisp_gsm_sec_init does not initialise sec_gsm_slock_hist')
lp = body('tisp_gsm_sec_long_process_api')
if lp.count('&sec_gsm_slock_hist') != 4:
    bad.append('tisp_gsm_sec_long_process_api: expected 2 lock/unlock pairs on sec_gsm_slock_hist')
# openimp #1565: the main path (vendor 0x70798 / 0x70c04) on main_gsm_slock_hist
if 'private_spin_lock_init(&main_gsm_slock_hist)' not in body('tisp_gsm_main_init'):
    bad.append('tisp_gsm_main_init does not initialise main_gsm_slock_hist')
lp = body('tisp_gsm_main_long_process_api')
if lp.count('&main_gsm_slock_hist') != 4 or 'sec_gsm_slock_hist' in lp:
    bad.append('tisp_gsm_main_long_process_api: expected 2 lock/unlock pairs on main_gsm_slock_hist')
for fn in ('tisp_gsm_get_hist_bin', 'tisp_gsm_set_hist_bin'):
    b = body(fn)
    if not re.search(r'channel == 0\) \{\n\s*lock = &main_gsm_slock_hist;', b) or 'lock = &sec_gsm_slock_hist;' not in b:
        bad.append(fn + ': channel 0 -> main_gsm_slock_hist, else sec_gsm_slock_hist')
if 'BUILD_BUG_ON(sizeof(spinlock_t) != sizeof(int32_t));' not in body('private_spin_lock_init'):
    bad.append('private_spin_lock_init: no BUILD_BUG_ON on the 4 byte spinlock')
if 'BUILD_BUG_ON(sizeof(struct mutex) != 16);' not in body('private_raw_mutex_init'):
    bad.append('private_raw_mutex_init: no BUILD_BUG_ON on the 16 byte mutex')
for b in bad: print('FAIL ' + b)
sys.exit(1 if bad else 0)
PY
}
if [ $mut = 0 ]; then
	check "$F" && echo "check_t40_gsm_locks_1562: ok"; exit $?
fi
check "$F" >/dev/null || { echo "check_t40_gsm_locks_1562: base red"; exit 1; }
T=$(mktemp); trap 'rm -f "$T"' EXIT
n=0
while IFS='|' read -r name e; do
	[ -n "$name" ] || continue
	sed "$e" "$F" > "$T"
	cmp -s "$T" "$F" && { echo "check_t40_gsm_locks_1562: mutant $name did not apply"; exit 1; }
	check "$T" >/dev/null && { echo "check_t40_gsm_locks_1562: mutant $name survived"; exit 1; }
	n=$((n + 1))
done <<'M'
old_lock|0,/__private_spin_lock_irqsave((uint32_t)(uintptr_t)&sec_gsm_slock_hist, /s//__private_spin_lock_irqsave((uint32_t)(uintptr_t)((char *)\&stMainAwbInterOri + 0x6580), /
main_lp_sec|0,/__private_spin_lock_irqsave((uint32_t)(uintptr_t)&main_gsm_slock_hist, /s//__private_spin_lock_irqsave((uint32_t)(uintptr_t)\&sec_gsm_slock_hist, /
no_main_init|s/private_spin_lock_init(&main_gsm_slock_hist);/(void)0;/
main_sec|0,/lock = &main_gsm_slock_hist;/s//lock = \&sec_gsm_slock_hist;/
no_init|s/private_spin_lock_init(&sec_gsm_slock_hist);/private_spin_lock_init(\&main_gsm_slock_hist);/
no_bug_spin|/BUILD_BUG_ON(sizeof(spinlock_t) != sizeof(int32_t));/d
no_bug_mutex|/BUILD_BUG_ON(sizeof(struct mutex) != 16);/d
M
echo "check_t40_gsm_locks_1562: $n mutants killed"
