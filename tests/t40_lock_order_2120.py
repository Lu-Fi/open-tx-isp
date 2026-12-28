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
check(0 <= w.find('t40_pipe_lock()') < w.find('regtrace_isp_block_init_once(') < w.find('t40_pset_replay(') < w.find('t40_pipe_unlock()'),
      'the block-init work replays the sets without the pipeline lock')
seen = reach('regtrace_core_event_stream')
check('regtrace_tx_isp_open' not in seen and 'regtrace_tx_isp_release' not in seen, 'a stream start reaches regtrace_tx_isp_open_lock')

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
rel = body['regtrace_tx_isp_release']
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

if err:
    print('\n'.join(err))
    sys.exit(1)
print('ok: %d functions, %d with a mutex, %d writers of the stream state' % (len(body), len(holders), len(writers)))
