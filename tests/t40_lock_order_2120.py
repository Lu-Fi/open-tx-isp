#!/usr/bin/env python3
"""t40_lock_order_2120.py <driver/t40>: lock order of the T40 stream path, from the source (openimp #2120).

Call graph: every function name another function mentions counts as a call (calls, callbacks, function tables), so the
graph shows more paths than there are, never fewer.  tx_isp_send_event_to_remote() leads to the core pad handler.
Exit 0 and "ok", or one line per broken rule.
"""
import collections
import os
import re
import sys

d = sys.argv[1]
text = ''
for name in ['tx_isp_t40_recovered.c'] + sorted(f for f in os.listdir(d) if f.endswith(('.h', '.inc'))):
    with open(os.path.join(d, name), encoding='utf-8', errors='surrogateescape') as f:
        text += f.read() + '\n'
text = re.sub(r'/\*.*?\*/|//[^\n]*|"(?:\\.|[^"\\\n])*"', lambda m: '\n' * m.group(0).count('\n') + ' ', text, flags=re.S)

body = {}
for m in re.finditer(r'^(?:[A-Za-z_][^\n;={}]*?[ *])?([A-Za-z_]\w*)\s*\(([^;{}]*?)\)[^;{}()]*\n\{\n(.*?)^\}', text, re.S | re.M):
    if m.group(1) not in ('if', 'for', 'while', 'switch', 'do'):
        body[m.group(1)] = body.get(m.group(1), '') + m.group(3)      # both halves of an #if count
word = {f: set(re.findall(r'\b[A-Za-z_]\w*\b', b)) for f, b in body.items()}
calls = {f: {w for w in ws if w in body and w != f} for f, ws in word.items()}
callers = collections.defaultdict(set)
for f, c in calls.items():
    for g in c:
        callers[g].add(f)

err = []
def check(ok, what):
    if not ok:
        err.append(what)

def reach(f, stop=()):
    seen, todo = {f: None}, [f]
    while todo:
        x = todo.pop()
        for g in calls.get(x, ()):
            if g not in seen and g not in stop:
                seen[g] = x
                todo.append(g)
    return seen

def path(seen, f):
    out = []
    while f:
        out.append(f)
        f = seen[f]
    return ' <- '.join(out)

PIPE, PIPE_LOCK = 't40_pipe_mutex', 't40_pipe_lock'
need = [PIPE_LOCK, 't40_pipe_unlock', 't40_msca_lock', 'ispcore_interrupt_service_routine', 't40_pset_replay',
        'regtrace_t40_msca_cfg_program', 'regtrace_isp_block_init_workfn', 'regtrace_ispcore_pad_event_handle']
for f in need:
    check(f in body, 'function %s not found' % f)
if err:
    print('\n'.join(err))
    sys.exit(1)
check(len(body) > 1200, 'only %d functions parsed' % len(body))

# 1. the pipeline lock is the outer lock: who holds another mutex does not reach it
holders = {f: set(re.findall(r'\bmutex_lock(?:_interruptible|_nested)?\s*\(\s*([^,)]+)', b)) for f, b in body.items()}
holders = {f: v for f, v in holders.items() if v}
check(len(holders) > 40, 'only %d functions with a mutex found' % len(holders))
outer = {'&regtrace_tx_isp_open_lock'}
for f, locks in sorted(holders.items()):
    if f in (PIPE_LOCK, 't40_pset_replay') or locks <= outer:
        continue
    seen = reach(f)
    check(PIPE_LOCK not in seen, '%s holds %s and reaches the pipeline lock: %s'
          % (f, ', '.join(sorted(locks)), path(seen, PIPE_LOCK) if PIPE_LOCK in seen else ''))
# the replay holds its own lock and runs sets that take the pipeline lock: only with the pipeline lock taken before
check(callers['t40_pset_replay'] == {'regtrace_core_event_stream', 'regtrace_isp_block_init_workfn'},
      't40_pset_replay has another caller: %s' % sorted(callers['t40_pset_replay']))
w = body['regtrace_isp_block_init_workfn']
check(0 <= w.find('t40_pipe_lock()') < w.find('regtrace_isp_block_init_sync(') < w.find('t40_pset_replay(') < w.find('t40_pipe_unlock()'),
      'the block-init work replays the sets without the pipeline lock')
seen = reach('regtrace_core_event_stream')
check('regtrace_tx_isp_open' not in seen and 'regtrace_tx_isp_release' not in seen and 't40_session_end_late' not in seen, 'a stream start reaches regtrace_tx_isp_open_lock')

# 2. the stream state is only touched under the pipeline lock
entry = sorted(f for f in body if f.endswith('_excl') and PIPE_LOCK in word[f])
locked = [f[:-5] for f in entry]
check(len(entry) == 7, 'locking entries: %s' % entry)
for f, e in zip(locked, entry):
    b = body[e]
    check(callers[f] == {e}, '%s is called without the lock by %s' % (f, sorted(callers[f] - {e})))
    check(0 <= b.find('t40_pipe_lock()') < b.find(f + '(') < b.find('t40_pipe_unlock()') and b.count('return') == 1,
          '%s does not hold the lock around the call' % e)
state = {'regtrace_vinum_vic_refcnt', 'regtrace_vinum_csi_refcnt', 'regtrace_core_irq_stream_refcnt', 'regtrace_t40_pipe_parked',
         'regtrace_msca_ch_en'}
write = re.compile(r'(?:\b(?:%s)\b(?:\[\w+\])?\s*(?:=[^=]|\+\+|--|[|&]=))' % '|'.join(sorted(state)))
def held(f, up=()):
    """every way into f comes through a function that holds the pipeline lock"""
    if f in locked or PIPE_LOCK in word[f]:
        return True
    return bool(callers[f]) and all(g in up or held(g, up + (f,)) for g in callers[f])
writers = sorted(f for f, b in body.items() if write.search(b))
check(len(writers) >= 6, 'only %d writers of the stream state found' % len(writers))
for f in writers:
    check(held(f), '%s changes the stream state without the pipeline lock (from %s)' % (f, sorted(callers[f])))
# #2576: a flip reprograms all outputs; only the interrupt (tuning event) does it without the lock
flip = sorted(f for f in callers['tisp_hv_flip_enable'] if not held(f))
check(len(callers['tisp_hv_flip_enable']) >= 2 and len(flip) == 1 and flip[0] in reach('ispcore_interrupt_service_routine'),
      'flip without the pipeline lock from process context: %s' % flip)
rel = body['t40_session_end']
check(0 <= rel.find('t40_pipe_lock()') < rel.find('regtrace_t40_pipe_session_end()') < rel.find('regtrace_t40_core_slake_reset()')
      < rel.find('t40_pipe_unlock()'), 'the last close stops and resets the pipeline without the lock')

# 3. the interrupt does not take the pipeline lock
seen = reach('ispcore_interrupt_service_routine')
check(PIPE_LOCK not in seen, 'the interrupt reaches %s' % (path(seen, PIPE_LOCK) if PIPE_LOCK in seen else ''))

# 4. MSCA registers: programmed under the state spinlock, which nothing inside takes again
b = body['regtrace_t40_msca_cfg_program']
lo, hi = b.find('spin_lock_irqsave(t40_msca_lock(0), flags)'), b.find('spin_unlock_irqrestore(t40_msca_lock(0), flags)')
check(0 < lo < hi, 'the MSCA geometry is programmed without the state lock')
inside = b[lo:hi]
check('return' not in re.findall(r'\w+', inside), 'the MSCA geometry leaves with the state lock held')
check(b[:lo].count('regtrace_core_write(') == 0 and 'regtrace_core_write(' not in b[hi:], 'MSCA write outside the state lock')
check('regtrace_msca_ch_en' not in b[:lo], 'the channel mask is read before the state lock')
check('regtrace_sensor_dimensions' not in inside, 'the sensor size (may read a file) is taken under the state lock')
for g in sorted({w for w in re.findall(r'\w+', inside) if w in body and w != 't40_msca_lock'}):
    seen = reach(g)
    bad = [x for x in seen if 't40_msca_lock' in word[x] or '0x740' in word[x] or 'mutex_lock' in word[x] or 'msleep' in word[x]
           or 'schedule' in word[x]]
    check(not bad, 'under the MSCA state lock: %s' % (path(seen, bad[0]) if bad else ''))
for f in ('regtrace_t40_msca_write_work_en', 't40_isr_frame_use_tick', 't40_isr_frame_use_start', 'regtrace_t40_msca_state_seed'):
    b = body[f]
    check(b.count('spin_lock') == 1 and b.count('spin_unlock') == 1 and b.count('t40_msca_lock(') == 2, '%s without the MSCA state lock' % f)
check(re.search(r'memset\(state, 0, 1856\)', body.get('t40_msca_init_state', '')), 'the MSCA state init clears the lock word')

# 5. hardware statistics
for f, n in (('tisp_ae_main_interrupt_static', 1), ('tisp_ae_main_interrupt_hist', 1), ('regtrace_t40_tuning_copy_ae_stats', 2),
             ('regtrace_frame_3a_sample', 1)):
    b = body.get(f, '')
    check(len(re.findall(r'spin_lock(?:_irqsave)?\(&t40_ae_hw_lock', b)) == n and
          len(re.findall(r'spin_unlock(?:_irqrestore)?\(&t40_ae_hw_lock', b)) == n, '%s: AE statistics lock' % f)
check(not re.search(r'local_irq_save[^}]{0,200}(?:t40_ae_hw_zones|T40_AE_BINS)', text, re.S), 'AE statistics copied with local_irq_save only')

# 6. the CCM record: every recompute under its own innermost lock
LOCK, UNLOCK = 'mutex_lock(&t40_ccm_state_lock)', 'mutex_unlock(&t40_ccm_state_lock)'
work = re.compile(r'\b(?:t40_ccm_params_refresh|t40_ccm_ev_ct_update|t40_ccm_main_ct_update|t40_ccm_main_ev_update|regtrace_ccm_main_init_lit)\(')
inner = {'t40_ccm_main_ct_update', 't40_ccm_main_ev_update', 'regtrace_ccm_main_init_lit'}      # called with the lock held
users = sorted(f for f, b in body.items() if work.search(b) and f not in inner)
check(len(users) >= 6, 'only %d users of the CCM record found' % len(users))
for f in users:
    part, held_now = re.split(r'(mutex_(?:un)?lock\(&t40_ccm_state_lock\))', body[f]), False
    for p in part:
        if p in (LOCK, UNLOCK):
            check(held_now == (p == UNLOCK), '%s: CCM record lock not paired' % f)
            held_now = p == LOCK
        elif held_now:
            check('return' not in re.findall(r'\w+', p), '%s leaves with the CCM record lock held' % f)
            for g in {w for w in re.findall(r'\w+', p) if w in body}:
                seen = reach(g)
                bad = [x for x in seen if 'mutex_lock' in word[x]]
                check(not bad, 'under the CCM record lock: %s' % (path(seen, bad[0]) if bad else ''))
        else:
            check(not work.search(p), '%s recomputes the CCM record without its lock' % f)
    check(not held_now, '%s ends with the CCM record lock held' % f)

# 7. the LCE, defog and ADR contexts (#2611): a second stream start frees them.  Everybody but the init, the clean-up and the
# interrupt (the clean-up waits for it) looks at the pointer and uses the context under one innermost lock.
def regions(f, lock, unlock):
    """(text, held) parts of the body, in text order; after an early unlock + return the rest is held"""
    now, out = False, []
    b = re.sub(re.escape(unlock) + r';\s*(?:kfree\(\w+\);\s*)?return\b[^;]*;(?=\s*\S)', ' ', body[f])
    for p in re.split('(%s|%s)' % (re.escape(lock), re.escape(unlock)), b):
        if p == lock:
            check(not now, '%s takes %s twice' % (f, lock))
            now = True
        elif p == unlock:
            check(now, '%s: %s without the lock' % (f, unlock))
            now = False
        else:
            out.append((p, now))
    check(not now, '%s ends with %s held' % (f, lock))
    return out

for ptr, lock, unlock, own, least in (
        ('t40_lce', 'T40_STAT_EVENT_LOCK()', 'T40_STAT_EVENT_UNLOCK()', {'t40_lce_init', 't40_lce_isr', 't40_lce_process', 't40_lce_cleanup'}, 5),
        ('t40_dfg', 'T40_STAT_EVENT_LOCK()', 'T40_STAT_EVENT_UNLOCK()',
         {'t40_defog_init', 't40_dfg_isr', 't40_dfg_process', 't40_defog_cleanup_state'}, 5),
        ('t40_adr', 'mutex_lock(&t40_adr_lock)', 'mutex_unlock(&t40_adr_lock)',
         {'t40_adr_init', 't40_adr_isr', 't40_adr_process', 't40_adr_cleanup', 't40_tisp_par_absent'}, 4)):
    users = sorted(f for f in body if ptr in word[f] and f not in own)
    check(len(users) >= least, 'only %d users of %s found' % (len(users), ptr))
    for f in users:
        for p, now in regions(f, lock, unlock):
            check(now or not re.search(r'\b%s\b' % ptr, p), '%s uses %s without the lock its clean-up takes' % (f, ptr))
            check(not now or 'return' not in re.findall(r'\w+', p), '%s leaves with the lock of %s held' % (f, ptr))
            for g in {w for w in re.findall(r'\w+', p) if now and w in body}:
                seen = reach(g)
                bad = [x for x in seen if re.search(r'\bmutex_(?:try)?lock|T40_STAT_EVENT_LOCK', body[x])]
                check(not bad, 'under the lock of %s: %s' % (ptr, path(seen, bad[0]) if bad else ''))
# the HLDC record (#2613): same rule; the three helpers run under the caller's lock, the day/night step only reads and is kept
# apart from the init by the running-mode lock (rule 8), the /dev/tisp table only holds the address
hldc = {'t40_hldc_para', 'tisp_hldc_con_par_cfg', 'tisp_hldc_par_refresh', 'tiziano_hldc_params_refresh'}
rec = re.compile(r'\b(?:main_hldc_para|sec_hldc_para|%s)\b' % '|'.join(sorted(hldc)))
users = sorted(f for f in body if rec.search(body[f]) and f not in hldc | {'t40_tisp_par_block', 'regtrace_t40_refresh_daynight_pipeline'})
check(len(users) == 6, 'users of the HLDC record: %s' % users)
for f in users:
    for p, now in regions(f, 'mutex_lock(&t40_hldc_lock)', 'mutex_unlock(&t40_hldc_lock)'):
        check(now or not rec.search(p), '%s uses the HLDC record without its lock' % f)
        check(not now or 'return' not in re.findall(r'\w+', p), '%s leaves with the HLDC lock held' % f)
        for g in {w for w in re.findall(r'\w+', p) if now and w in body}:
            seen = reach(g)
            bad = [x for x in seen if re.search(r'\bmutex_(?:try)?lock|T40_STAT_EVENT_LOCK|kmalloc', body[x])]
            check(not bad, 'under the HLDC lock: %s' % (path(seen, bad[0]) if bad else ''))
for f in ('tisp_hldc_set_attr', 'tisp_hldc_param_array_get', 'tisp_hldc_param_array_set'):
    check(re.search(r'if \(!para\) \{\s*(?:isp_printf[^;]*;\s*)?mutex_unlock\(&t40_hldc_lock\);\s*return', body[f]),
          '%s works on a record that is not there' % f)
for f, g in (('t40_lce_event', 't40_lce_process'), ('t40_dfg_event', 't40_dfg_process')):
    check(callers[g] == {f} and all(now or g not in p for p, now in regions(f, 'T40_STAT_EVENT_LOCK()', 'T40_STAT_EVENT_UNLOCK()')),
          '%s runs without the lock' % g)

# 8. the running-mode lock: the block init (frees and rebuilds the blocks) and every bank switch hold it, once
RM = '&regtrace_t40_running_mode_lock'
RML, RMU = 'mutex_lock(%s)' % RM, 'mutex_unlock(%s)' % RM
def rm_held(g, up=()):
    """every call of g is made with the running-mode lock held"""
    if not callers[g]:
        return False
    for f in callers[g] - set(up):
        if all(now or not re.search(r'\b%s\b' % g, p) for p, now in regions(f, RML, RMU)):
            continue
        if RM in word_locks[f] or not rm_held(f, up + (g,)):
            return False
    return True
word_locks = {f: set(re.findall(r'\bmutex_(?:try)?lock\s*\(\s*([^,)]+)', b)) for f, b in body.items()}
for g in ('regtrace_isp_block_init_once', 'regtrace_t40_running_mode_apply', 'regtrace_t40_refresh_daynight_pipeline'):
    check(g in body and rm_held(g), '%s runs without the running-mode lock (from %s)' % (g, sorted(callers[g])))
waits = {f for f, b in body.items() if RML in b}
check(len(waits) >= 10, 'only %d functions wait for the running-mode lock' % len(waits))
inside = set()
for f in sorted(f for f in body if RM in word_locks[f]):
    text_held = body[f] if 'mutex_trylock(' + RM in body[f] else ' '.join(p for p, now in regions(f, RML, RMU) if now)
    for g in {w for w in re.findall(r'\w+', text_held) if w in body and w != f}:
        seen = reach(g)
        bad = sorted(waits & set(seen))
        check(not bad, '%s holds the running-mode lock and waits for it: %s' % (f, path(seen, bad[0]) if bad else ''))
        for x in seen:
            inside |= word_locks[x]
# what is taken under it is never held by somebody who waits for it (an AE pass and the frame-done follow only try it)
check('&t40_ae_pass_mutex' in inside, 'the block init does not reach the AE pass lock')
for f in sorted(f for f in body if word_locks[f] & (inside - {RM})):
    for lock in sorted(word_locks[f] & (inside - {RM})):
        lock = lock.strip()
        for p, now in regions(f, 'mutex_lock(%s)' % lock, 'mutex_unlock(%s)' % lock) if 'mutex_lock(%s)' % lock in body[f] else ():
            for g in {w for w in re.findall(r'\w+', p) if now and w in body and w != f}:
                seen = reach(g)
                bad = sorted(waits & set(seen))
                check(not bad, '%s holds %s and waits for the running-mode lock: %s' % (f, lock, path(seen, bad[0]) if bad else ''))

if err:
    print('\n'.join(err))
    sys.exit(1)
print('ok: %d functions, %d with a mutex, %d writers of the stream state' % (len(body), len(holders), len(writers)))
