#!/usr/bin/env python3
"""check_t41_dn_1425.py [--mutate] [rec.c]   (Lu-Fi/openimp #1425, low findings of the #1364 day/night review)
Source guard for driver/t41/tx_isp_t41_recovered.c:
 L1 the day/night bank worker latches the POS word of the copied bank (bytes 36..67, stock 0x6bb0c..0x6bb68) when the
    bank word +0x17fe8 is 1 (pos_value, byte pos_en = 1), right after tisp_params_copy;
 L2 t41_tmo_stream_stop (also reached from tisp_deinit) clears t41_dn_frame_pending after cancelling the bank work;
 L6 t41_clm_vendor_load reloads the CSC parameters on a forced (dn) refresh also when the CT is unset (stock 0x64fa4).
--mutate: removing each of the three must fail the check."""
import os, re, sys
mut = '--mutate' in sys.argv; args = [a for a in sys.argv[1:] if a != '--mutate']
p = args[0] if args else os.path.join(os.path.dirname(os.path.abspath(__file__)), '../driver/t41/tx_isp_t41_recovered.c')
src = open(p).read()

def body(t, head):
    i = t.index(head); j = t.index('\n}\n', i); return t[i:j]

def check(t):
    bad = []
    w = body(t, 'static void t41_dn_bank_workfn(struct work_struct *work)\n{')
    c = w.find('tisp_params_copy(0, bank'); l1 = w.find('pos = (pos & ~(1U << i)) + ((uint32_t)p[36 + i] << i);')
    if not (0 <= c < l1 and '(p + 0x17fe8) == 1' in w and '*(uint8_t *)&pos_en = 1;' in w and 'pos_value = pos;' in w):
        bad.append('L1 POS latch after tisp_params_copy')
    s = body(t, 'static void t41_tmo_stream_stop(void)\n{')
    if not re.search(r'cancel_work_sync\(&t41_dn_bank_work\);\s*(/\*.*?\*/\s*)?WRITE_ONCE\(t41_dn_frame_pending, 0\);', s, re.S):
        bad.append('L2 t41_dn_frame_pending cleared on stream stop')
    v = body(t, 'static void t41_clm_vendor_load(unsigned int ct, int force)')
    g = v.find('if (!ct || ct > 100000) {'); e = v.find('return;', g)
    if not (g >= 0 and 'tisp_csc_api_get(0' in v[g:e] and 'vae_tisp_clm_write_csc_para' in v[g:e]):
        bad.append('L6 CSC reload on a forced refresh with unset CT')
    return bad

bad = check(src)
for b in bad: print('FAIL', b)
ok = not bad
if mut and ok:
    for name, a, b in (('L1', '*(uint8_t *)&pos_en = 1;\n\t\t\t}', '\n\t\t\t}'),
                       ('L2', 'WRITE_ONCE(t41_dn_frame_pending, 0);', ''),
                       ('L6', '\t\t\ttisp_csc_api_get(0, (uint32_t)(uintptr_t)(info + 4));\n\t\t\tvae_tisp_clm_write_csc_para', '\t\t\tvae_tisp_clm_write_csc_para')):
        if a not in src or not check(src.replace(a, b, 1)):
            print('FAIL mutate %s not detected' % name); ok = False
print('t41_dn_1425_check: %s' % ('ok' if ok else 'FAIL')); sys.exit(0 if ok else 1)
