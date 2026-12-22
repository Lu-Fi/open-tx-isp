#!/usr/bin/env python3
"""oracle_t41_dfg_c.py STOCK_T41_KO NEW_O --base BASE_O [--n N] [--list FILE]            (openimp #539 / #1480)

Proof for the T41 defog functions rewritten into readable C (driver/t41/tx_isp_t41_dfg_c.inc).
NEW_O: tx_isp_t41_recovered.o of the tree with the rewrite; BASE_O: the same object built before the rewrite (every
defog function still the instruction-by-instruction translation of the vendor module).  Emulators as in
oracle_t41_vae_direct_1480.py.  Each function listed in tools/t41_vae/c_functions_dfg.txt that has a case generator
here runs N random cases in the vendor module (stock function), BASE_O and NEW_O (register-form entry vae_<name>):
the result word (where the function has one), the output buffers and, for the functions that work on the channel's
defog block (the calls of one case carry the state), the info, tuning, work and reg2 blocks, the ISP register writes
and the kfree / vfree calls must be equal in all three.  A case in which our side counts a guard note (divide by zero:
the vendor's result is undefined there) is compared BASE_O against NEW_O only.
tisp_defog_process (calls Tiziano_defog_soft and the register writer) is proven by the frame run of
oracle_t41_vae_direct_1480.py --defog (register writes == vendor, module data == before).
Prints the instructions per call and how much of each previous body the cases executed.  Exit 1 on any difference
or when a listed function has no case and is not named in CHAIN_ONLY.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import oracle_t41_vae_direct_1480 as D
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0

K0 = D.K0; LOW = K0 | D.LOW_PHYS; CSP = K0 | (D.SP_PHYS + 0x8000); VSP = K0 | (D.SP_PHYS + D.SP_SZ - 0x1000); M32 = 0xffffffff
BA, BB, BC, OUT = LOW + 0x1000, LOW + 0x2000, LOW + 0x3000, LOW + 0x4000        # argument buffers
INFO, PAR, WORK, REC = LOW + 0x5000, LOW + 0x6000, LOW + 0x8000, LOW + 0xa000   # defog block of the channel
INFO2, WORK2, REG2, BUS = LOW + 0x5800, LOW + 0x9000, LOW + 0xc000, 0x01234000  # second channel's block; reg2 block; bus address of REC
for _n in ('kfree', 'vfree'):    # frees are part of the compared call record (with the register writes)
    D.HLE[_n] = lambda e, _n=_n: (e.regs.append((_n, e.get_reg(UC_MIPS_REG_A0))), 0)[1]
CHAIN_ONLY = {'tisp_defog_process'}


def rb(rnd, n, bits=8): return bytes(rnd.getrandbits(bits) for _ in range(n))


def image(rnd):
    k = rnd.random()
    if k < .3: return rb(rnd, 180)
    if k < .5: return rb(rnd, 180, 4)
    base = rnd.randrange(256)
    return bytes(max(0, min(255, base + rnd.randrange(-9, 10))) for _ in range(180))


def kernel(rnd, n):
    if rnd.random() < .04: return bytes(n)                    # all weights 0: divide by zero
    return rb(rnd, n, rnd.choice([2, 4, 8])) if rnd.random() < .8 else bytes([rnd.choice([0, 1])] * n)


# case: (writes [(addr, bytes)], calls [(name, regs, stack)], reads [(addr, len)])
def c_cmp(rnd):
    a = rb(rnd, 16); b = bytearray(a)
    if rnd.random() < .6: b[rnd.randrange(12)] ^= 1 << rnd.randrange(8)
    return [(BA, a), (BB, bytes(b))], [('dfg_array_cmp', (BA, BB, rnd.choice([0, 1, 5, 5, 9, 12, M32, rnd.randrange(13)])), ())], []


def c_max(rnd):
    dst = rnd.choice([OUT, OUT, BA])
    return [(BA, image(rnd)), (OUT, rb(rnd, 256))], [('tisp_defog_max_filter', (BA, dst), ())], [(BA, 256), (OUT, 256)]


def c_f9(rnd):
    dst = rnd.choice([OUT, OUT, BA])
    return [(BA, image(rnd)), (BC, kernel(rnd, 9)), (OUT, rb(rnd, 256))], [('tisp_defog_img_filter9', (BA, dst, BC), ())], [(BA, 256), (OUT, 256)]


def c_f25(rnd):
    dst = rnd.choice([OUT, OUT, BA])
    return [(BA, image(rnd)), (BC, kernel(rnd, 25)), (OUT, rb(rnd, 256))], [('tisp_defog_img_filter25', (BA, dst, BC), ())], [(BA, 256), (OUT, 256)]


def thresholds(rnd):
    t = [rnd.getrandbits(rnd.choice([12, 20, 32])) for _ in range(9)]
    if rnd.random() < .9: t.sort()
    return t


def near(rnd, t): return rnd.choice([rnd.choice(t) + rnd.randrange(-2, 3), rnd.randrange(min(t), max(t) + 2), rnd.getrandbits(32), 0]) & M32


def c_itp(rnd):
    t = thresholds(rnd)
    return ([(BA, struct.pack('<9I', *t)), (BB, rb(rnd, 80)), (OUT, rb(rnd, 16))],
            [('tisp_defog_interp_trans_k', (near(rnd, t), BA, BB, BB + 16), (BB + 32, BB + 48, BB + 64, OUT))], [(OUT, 16)])


def c_str(rnd):
    return ([(BA, rb(rnd, 16)), (OUT, rb(rnd, 16))],
            [('tisp_defog_strength_itp', (rnd.choice([rnd.randrange(256), rnd.randrange(256), 128, 127, 129, 0, 255, rnd.getrandbits(32)]), BA, OUT), ())], [(OUT, 16)])


def c_pm(rnd):
    return [(OUT, rb(rnd, 8))], [('tisp_defog_pm_get_regsize', (rnd.getrandbits(32), OUT), ()), ('tisp_defog_api_set_strength', (rnd.getrandbits(8),), ()),
                                 ('tisp_defog_api_get_strength', (OUT,), ())], [(OUT, 8)]


def c_state(rnd):
    """get_data, update_trans_k and three exposure values on one random defog block (state carried); 3 in 10 with a
    table that gives the trans_k already in use"""
    ch = rnd.randrange(2); t = thresholds(rnd); ev0 = near(rnd, t)
    par = bytearray(rb(rnd, 1024)); struct.pack_into('<I', par, 0, rnd.choice([ev0, ev0, near(rnd, t)])); par[622] = rnd.choice([0, 0, 0, 0, 1, 7])
    struct.pack_into('<9I', par, 644, *t)
    if rnd.random() < .3:           # flat table rows equal to trans_k: the exposure value changes, trans_k does not (map stays)
        for j in range(5): par[680 + 9 * j:689 + 9 * j] = bytes([par[180 + j]]) * 9
    info = struct.pack('<12I', 0, 0, 0, PAR, WORK, 0, ev0, 0, 0, 0, rnd.randrange(4), 0)
    evs = []
    for _ in range(3):
        v = rnd.choice([near(rnd, t) << 10 | rnd.getrandbits(10), ev0 << 10, rnd.getrandbits(rnd.choice([30, 42, 43, 64]))])
        if rnd.random() < .3 and evs: v = evs[-1]
        evs.append(v)
    calls = [('tisp_defog_get_data', (ch, REC), ()), ('tisp_defog_update_trans_k', (ch,), ())] + [('tisp_defog_ev_update', (ch, 0, v & M32, v >> 32), ()) for v in evs]
    return ([(INFO, info), (PAR, bytes(par)), (WORK, rb(rnd, 4096)), (REC, rb(rnd, 1536)), ('info', ch)], calls, [(INFO, 48), (PAR, 1024), (WORK, 4096)])


def par_block(rnd):
    t = thresholds(rnd); par = bytearray(rb(rnd, 728)); par[622] = rnd.choice([0, 0, 0, 1, 7]); struct.pack_into('<9I', par, 644, *t)
    for o in (284, 317, 335, 353, 354, 355, 356, 357, 358):          # gain and strengths: both sides of 64 / 128
        if rnd.random() < .5: par[o] = rnd.choice([0, 1, 63, 64, 65, 127, 128, 129, 255])
    return par, t


def info_block(rnd, par=PAR, work=WORK, **kw):
    f = dict(stat_buf=REC, stat_bus=BUS, ev=rnd.getrandbits(rnd.choice([12, 20, 32])), dim0=rnd.randrange(20, 300), dim1=rnd.randrange(20, 300),
             wdr=rnd.choice([0, 0, 1, 5]), frames=rnd.randrange(4), zoomk=rnd.getrandbits(8), night=rnd.choice([0, 0, 1, 2]), v0=0, v1=0, reg2=REG2)
    f.update(kw)
    return struct.pack('<11I4B3I', 0, f['stat_buf'], f['stat_bus'], par, work, f['reg2'], f['ev'], f['dim0'], f['dim1'], f['wdr'], f['frames'],
                       f['zoomk'], 0, 0, 0, f['night'], f['v0'], f['v1'])


def c_wei(rnd):
    n = rnd.choice([0, 1, 2, rnd.randrange(40), rnd.randrange(700)]); top = rnd.choice([32, 32, 8, 3]); lo = rnd.randrange(33 - top)
    return ([(BA, bytes(lo + rnd.randrange(top) for _ in range(n)) + b'\xff' * 8), (BB, rb(rnd, n + 8, rnd.choice([8, 8, 5, 2]))), (OUT, rb(rnd, 48))],
            [('defog_wei_interpcot', (n, BA, BB, OUT), ())], [(OUT, 48)])


def c_p2(rnd):
    """update_reg_para2 on a random tuning block, then the zone-image writer (tisp_defog_write_reg_para3, and through pm_resume)"""
    ch = rnd.randrange(2); par, _ = par_block(rnd)
    return ([(INFO, info_block(rnd)), (PAR, bytes(par)), (WORK, rb(rnd, 4096)), (REG2, rb(rnd, 512)), ('slots', INFO, INFO)],
            [('tisp_defog_update_reg_para2', (ch,), ()), ('tisp_defog_write_reg_para3', (ch,), ()), ('tisp_defog_pm_resume', (), ())],
            [(INFO, 64), (PAR, 1024), (WORK, 4096), (REG2, 512)])


def c_irq(rnd):
    """statistics interrupt: record k of channel 0's buffer (or none), frame counter of the channel; twice"""
    ch = rnd.randrange(2); calls = []
    fr = lambda: rnd.choice([0, 1, 5, 254, 255, 1 << 30, (1 << 30) + 5, 0x7fffffff, 0x80000000, 0xbfffffff, 0xffffffff, rnd.getrandbits(32)])
    w = [(INFO, info_block(rnd, frames=fr())), (INFO2, info_block(rnd, work=WORK2, stat_buf=0x10, stat_bus=BUS + 2048 * rnd.randrange(4), frames=fr())),
         (WORK, rb(rnd, 8192)), (REC, rb(rnd, 8192)), ('slots', INFO, INFO2)]
    for _ in range(2):
        calls.append(('rr', rnd.choice([BUS + 2048 * rnd.randrange(4), BUS + 2048 * rnd.randrange(4), BUS + 8192, BUS - 2048, BUS + 4, rnd.getrandbits(32)])))
        calls.append(('tisp_defog_interrupt_static', (ch,), ()))
    return w, calls, [(INFO, 64), (INFO2, 64), (WORK, 8192)]


def c_dei(rnd):
    """deinit: every buffer there or not, block there or not; the frees are in the call record"""
    ch = rnd.randrange(2); z = lambda v: rnd.choice([0, v, v])
    info = info_block(rnd, stat_buf=z(REC), stat_bus=z(BUS), work=z(WORK), reg2=z(REG2), v0=z(0xc0100000), v1=z(0xc0200000))
    sl = [0, 0]; sl[ch] = rnd.choice([INFO, INFO, INFO, 0]); sl[ch ^ 1] = rnd.choice([0, INFO2])
    return ([(INFO, info), (INFO2, rb(rnd, 64)), ('slots', sl[0], sl[1]), ('tpm', [rnd.choice([0, rnd.getrandbits(32)]) for _ in range(3)])],
            [('tisp_defog_deinit', (ch,), ())], [(INFO, 64), (INFO2, 64), ('slots',), ('tpm',)])


def c_mode(rnd):
    """day/night refresh, tuning block get / set, strength and WDR switch on one random defog block (state carried);
    the zone weights (defog_count_weight35abc) and the two register writers run inside"""
    ch = rnd.randrange(2); par, t = par_block(rnd); new, _ = par_block(rnd)
    if rnd.random() < .5: new[461] = par[461]
    zk = par[461] if rnd.random() < .5 else rnd.getrandbits(8)
    bank = BB - 0x16e00; tat = bytearray(rb(rnd, 512))
    for c in range(2): struct.pack_into('<I', tat, c * 128 + 216, rnd.choice([0, 1, 1, rnd.getrandbits(32)]))
    w = [(INFO, info_block(rnd, zoomk=zk, ev=near(rnd, t))), (PAR, bytes(par) + rb(rnd, 296)), (WORK, rb(rnd, 4096)), (REG2, rb(rnd, 512)), (BA, bytes(new)), (BB, rb(rnd, 2048)),
         (BC, bytes(tat)), (OUT, rb(rnd, 4096)), ('slots', INFO, INFO), ('tattr', rnd.choice([BC, BC, BC, 0])), ('bank', ch, bank, bank + 1024)]
    calls = [('tisp_defog_dn_params_refresh', (ch, rnd.choice([0, 1, 1, 7]), rnd.randrange(20, 300), rnd.randrange(20, 300)), ()),
             ('tisp_s_defog_ratio', (ch,), ()), ('tisp_defog_param_array_get', (ch, OUT, OUT + 0x800), ()),
             ('tisp_defog_wdr_en', (ch, rnd.choice([0, 1, 1, rnd.getrandbits(32)])), ()), ('tisp_defog_param_array_set', (ch, BA), ()),
             ('tisp_s_defog_ratio', (ch,), ())]
    return w, calls, [(INFO, 64), (PAR, 1024), (WORK, 4096), (REG2, 512), (OUT, 4096)]


def c_pms(rnd):
    return [(OUT, struct.pack('<I', OUT + 16) + rb(rnd, 2044))], [('rr', rnd.getrandbits(32)), ('tisp_defog_pm_suspend', (rnd.getrandbits(32), OUT), ())], [(OUT, 2048)]


def c_cw(rnd):
    """defog_count_weight35abc alone: image sizes up to 400 (1 in 15: 720 x 1280), any zoomk; 1 in 10: 5 MP / 4K, where the tables are cut"""
    if rnd.random() < .12:        # 5 MP / 4K with a large zoomk: the scaled tables pass 0x3fff (5 MP) / 0x1fff (4K) and are cut (t41dfg_cap_table)
        return ([(BA, rb(rnd, 64)), (BB, rb(rnd, 64)), (OUT, rb(rnd, 256))],
                [('defog_count_weight35abc', (*rnd.choice([(1620, 2880), (2160, 3840), (2160, 3840)]), rnd.choice([255, rnd.randrange(180, 256)]), BA),
                  (BB, OUT, OUT + 32, OUT + 64, OUT + 96, OUT + 128))], [(BA, 64), (BB, 64), (OUT, 256)])
    h, w = (720, 1280) if rnd.random() < .07 else (rnd.choice([0, 4, 9, 14, rnd.randrange(400)]), rnd.choice([0, 8, 17, rnd.randrange(400)])) if rnd.random() < .15 \
        else (rnd.randrange(20, 400), rnd.randrange(20, 400))
    return ([(BA, rb(rnd, 64)), (BB, rb(rnd, 64)), (OUT, rb(rnd, 256))],
            [('defog_count_weight35abc', (h, w, rnd.choice([rnd.getrandbits(8), 128, 255, 1, 0]), BA), (BB, OUT, OUT + 32, OUT + 64, OUT + 96, OUT + 128))],
            [(BA, 64), (BB, 64), (OUT, 256)])


def c_wr(rnd):
    """the writers of register groups 1 and 2 on a random tuning block (update_reg_para2 sets the table pointers)"""
    ch = rnd.randrange(2); par, _ = par_block(rnd)
    return ([(INFO, info_block(rnd)), (PAR, bytes(par)), (WORK, rb(rnd, 4096)), (REG2, rb(rnd, 512)), ('slots', INFO, INFO)],
            [('tisp_defog_update_reg_para2', (ch,), ()), ('tisp_defog_write_reg_para1', (ch,), ()), ('tisp_defog_write_reg_para2', (ch,), ())],
            [(PAR, 1024), (REG2, 512)])


def work_block(rnd):
    """work block for the frame work: counters and gains that give levels over the whole range, every switch of cfg"""
    n = rnd.choice([rnd.randrange(64, 40000), 11448, 25920]); code = rnd.randrange(4); wk = bytearray(rb(rnd, 4096))
    if rnd.random() < .1:         # tiny images (n < 64 zones, code 0): gains up to 2^30, the rounding bit of the level is set
        n = rnd.choice([2, 2, rnd.randrange(2, 64)]); code = 0
    top = rnd.choice([n * 300, n * 300, n * 120, n * 40, n * 600]) >> code
    struct.pack_into('<540I', wk, 0, *[min(rnd.randrange(top + 1), 0x1fffff) for _ in range(540)])
    struct.pack_into('<4I', wk, 2160, *[(0x80000000 + (m >> 1)) // m for m in (n, n + rnd.randrange(64), n + rnd.randrange(64), n + rnd.randrange(64))])
    struct.pack_into('<2I', wk, 2176, PAR + 175, PAR + 180)
    cfg = [rnd.choice([0, 0, 0, 1, 9]), rnd.choice([0, 0, 1, 3]), rnd.getrandbits(8), rnd.getrandbits(8), rnd.getrandbits(8), rnd.choice([1, 1, 1, 0, 2]),
           rnd.choice([rnd.randrange(1, 256), rnd.randrange(1, 32), rnd.randrange(1, 256), 0 if rnd.random() < .1 else 7]), rnd.getrandbits(8), rnd.getrandbits(8), rnd.choice([1, 1, 1, 0, 2])]
    if rnd.random() < .7: cfg[7] = rnd.randrange(32); cfg[8] = rnd.randrange(1, 64)
    if rnd.random() < .1: cfg[8] = 0            # hi = 0: a flat window (val 0, second frame) is at the upper bound: 0, not 255
    wk[2415:2425] = bytes(cfg); wk[2455] = rnd.randrange(12); wk[2456] = rnd.randrange(20); wk[2457] = code
    if rnd.random() < .04: wk[2381:2390] = bytes(9)             # all-zero 3 x 3 kernel: divide by zero
    if rnd.random() < .04: wk[2390:2415] = bytes(25)
    k = rnd.random()
    wk[3178:3434] = bytes(256) if k < .4 else bytes(rnd.choice([0, 1, 16, 17]) for _ in range(256)) if k < .8 else rb(rnd, 256)
    return wk


def c_soft(rnd):
    """Tiziano_defog_soft twice on one work block (luma of the last frame and the two level caches carried)"""
    ch = rnd.randrange(2); par, _ = par_block(rnd); kn = sorted(rnd.getrandbits(8) for _ in range(5))
    if rnd.random() < .15: kn = [rnd.getrandbits(8) for _ in range(5)]          # knots not rising / equal: divide by zero, negative spans
    if rnd.random() < .15: kn[1] = kn[0]        # two equal first knots: a luma on the knot takes the second segment
    par[175:180] = bytes(kn)
    w = [(INFO, info_block(rnd, v0=BA, v1=BB)), (PAR, bytes(par)), (WORK, bytes(work_block(rnd))), (BA, rb(rnd, 512)), (BB, rb(rnd, 256)), ('slots', INFO, INFO)]
    return w, [('Tiziano_defog_soft', (ch, WORK), ()), ('Tiziano_defog_soft', (ch, WORK), ())], [(WORK, 4096), (BA, 512), (BB, 256)]


def c_init(rnd):
    """tisp_defog_init with the tuning block at tparamsP + 0x13acc: sizes with and without the 1080p constants, weights kept
    (zoomk 128 and the sizes in the block) or worked out; all blocks are on the emulated heap (read as one image)"""
    ch = rnd.randrange(2); par, _ = par_block(rnd)
    big = rnd.random() < .3         # sizes with shift codes 1..3: weights kept (working them out takes 10^8 instructions), 1080p also without
    w, h = rnd.choice([(1920, 1080), (1920, 1080), (2880, 1620), (3840, 2160), (2560, 1440), (2304, 1296), (1600, 1200), (2592, 1944)]) if big else \
        rnd.choice([(1280, 720), (640, 360), (rnd.randrange(40, 700), rnd.randrange(40, 500)), (rnd.randrange(40, 700), rnd.randrange(40, 500)),
                    (rnd.randrange(40), rnd.randrange(500)), (rnd.randrange(700), rnd.randrange(22))])
    keep = rnd.random() < (.4 if not big else .25 if (w, h) == (1920, 1080) else 1)
    if keep:
        par[461] = 128; struct.pack_into('<2H', par, 624, w & 0xffff if not big and rnd.random() < .2 else w, h & 0xffff)
        if not big and rnd.random() < .2: struct.pack_into('<H', par, 626, 7)
    elif par[461] == 128 and rnd.random() < .5: struct.pack_into('<2H', par, 624, w & 0xffff, h & 0xffff ^ 1)
    return ([(PAR, bytes(par) + rb(rnd, 296)), (BA, struct.pack('<2I', w, h)), ('slots', 0, 0), ('tparamsP', ch, PAR - 0x13acc)],
            [('tisp_defog_init', (ch, BA), ())], [(PAR, 1024), ('heap', 0x3400)])


CASES = [('cmp', c_cmp, 1), ('max', c_max, 1), ('f9', c_f9, 1), ('f25', c_f25, 1), ('itp', c_itp, 2), ('str', c_str, 2), ('pm', c_pm, 1), ('state', c_state, 2),
         ('wei', c_wei, 2), ('p2', c_p2, 1), ('irq', c_irq, 1), ('dei', c_dei, 1), ('mode', c_mode, .34), ('pms', c_pms, 1),
         ('cw', c_cw, .5), ('wr', c_wr, 1), ('soft', c_soft, 2), ('init', c_init, .34)]
RESULT = {'dfg_array_cmp', 'tisp_defog_api_set_strength', 'tisp_defog_api_get_strength', 'tisp_defog_ev_update', 'tisp_defog_pm_get_regsize',
          'tisp_defog_write_reg_para3', 'tisp_defog_interrupt_static', 'tisp_defog_deinit', 'tisp_defog_wdr_en', 'tisp_defog_dn_params_refresh',
          'tisp_defog_param_array_get', 'tisp_defog_param_array_set', 'tisp_defog_pm_suspend', 'tisp_defog_pm_resume',
          'tisp_defog_write_reg_para1', 'tisp_defog_write_reg_para2', 'tisp_defog_init'}


def ours_tpm(e):
    """our PM callback table: tpm_cb_storage since openimp #1568 (older objects: the private dfg_tpm_cb)"""
    try:
        e.addr('dfg_tpm_cb'); return 'dfg_tpm_cb'
    except Exception:
        return 'tpm_cb_storage'


def run(e, vendor, case, swap=False):
    writes, calls, reads = case; out = []; ins = {}
    slots = e.addr('defog_info') if vendor else e.addr('dfg_bss') + 240
    tpm = e.addr('tpm_cb' if vendor else ours_tpm(e)) + 120
    e.kheap = K0 | D.KHEAP_PHYS; e.rr = 0
    if any(r[0] == 'heap' for r in reads): e.write(K0 | D.KHEAP_PHYS, bytes(0x3400))
    for w in writes:
        if w[0] == 'info':
            e.write(slots, struct.pack('<2I', 0, 0)); e.write(slots + 4 * w[1], struct.pack('<I', INFO))
        elif w[0] == 'slots': e.write(slots, struct.pack('<2I', w[1], w[2]))
        elif w[0] == 'tpm': e.write(tpm, struct.pack('<3I', *w[1]))
        elif w[0] == 'tattr': e.write(e.addr('tisp_tattr'), struct.pack('<I', w[1]))
        elif w[0] == 'tparamsP': e.write(e.addr('tparamsP' if vendor else 'tparamsP_storage') + 4 * w[1], struct.pack('<I', w[2]))
        elif w[0] == 'bank':        # tuning bin banks of the channel: day, night
            for nm, v in zip(('tparams_day', 'tparams_night'), w[2:][::-1] if swap else w[2:]): e.write(e.addr(nm if vendor else nm + '_storage') + 4 * w[1], struct.pack('<I', v))
        else: e.write(w[0], w[1])
    if not vendor: e.write(e.addr('vae_faults'), b'\0' * 4)
    for name, regs, stack in [c if len(c) == 3 else (c[0], c[1], None) for c in calls]:
        if name == 'rr': e.rr = regs; continue        # what system_reg_read gives from here on
        regs = list(regs) + [0] * (4 - len(regs)); e.regs.clear()
        e.max_insns = 400_000_000 if name in ('tisp_defog_init', 'defog_count_weight35abc') else 20_000_000        # init at 1080p works out the weights: 2 * 10^7
        if vendor:
            for k, w in enumerate(stack): e.write(VSP + 16 + 4 * k, struct.pack('<I', w))
            v0, _, n, stop = e.kcall(name, *regs); f = 0
        else:
            for k, w in enumerate(stack): e.write(CSP + 16 + 4 * k, struct.pack('<I', w))
            v0, _, n, stop = e.kcall('vae_' + name, *regs, CSP)
            f = struct.unpack('<I', e.read(e.addr('vae_faults'), 4))[0]
        ins[name] = ins.get(name, 0) + n
        rd = tuple(bytes(e.read(slots, 8)) if r[0] == 'slots' else bytes(e.read(tpm, 12)) if r[0] == 'tpm' else bytes(e.read(K0 | D.KHEAP_PHYS, r[1])) if r[0] == 'heap' else bytes(e.read(r[0], r[1])) for r in reads)
        out.append((stop, v0 if name in RESULT else 0, rd + (repr(e.regs).encode(),), f))
        if stop: break
    return out, ins


class Cover:
    def __init__(self, e, names):
        self.rng = {}; self.hit = {}
        for sym in e.elf.get_section_by_name('.symtab').iter_symbols():
            if sym.name.startswith('vae_') and sym.name[4:] in names and sym['st_info']['type'] == 'STT_FUNC':
                a = e.symaddr[sym.name]; self.rng[sym.name[4:]] = (a, a + sym['st_size']); self.hit[sym.name[4:]] = set()
        for n, (lo, hi) in self.rng.items():
            def hk(uc, addr, size, ud, n=n): self.hit[n].add(addr)
            e.uc.hook_add(UC_HOOK_CODE, hk, begin=lo, end=hi - 1)


if __name__ == '__main__':
    ap = argparse.ArgumentParser(); ap.add_argument('ko'); ap.add_argument('new'); ap.add_argument('--base', required=True)
    ap.add_argument('--n', type=int, default=300); ap.add_argument('--only', default='')
    ap.add_argument('--base-swaps-banks', action='store_true', help='BASE_O is from before the fix of openimp #1504 (tisp_s_defog_ratio read the '
                    'night bank by day and the day bank by night): it gets the two bank pointers exchanged')
    ap.add_argument('--list', default=os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 't41_vae', 'c_functions_dfg.txt'))
    a = ap.parse_args()
    names = [l.strip() for l in open(a.list) if l.strip() and not l.startswith('#')]
    eo = D.ours(a.new); eb = D.ours(a.base); ve = D.vendor_emu(a.ko); cov = Cover(eb, names)
    rc = 0; calls = {}; ins = {}; guards = 0; swapped = 0
    for tag, gen, mul in CASES:
        if a.only and tag not in a.only.split(','): continue
        rnd = random.Random(sum(map(ord, tag)) * 7919); bad = vbad = stopped = g = 0
        ncase = max(1, int(a.n * mul))
        for k in range(ncase):
            case = gen(rnd)
            on, i_n = run(eo, False, case); ob, i_b = run(eb, False, case, swap=a.base_swaps_banks); ov, i_v = run(ve, True, case)
            if a.base_swaps_banks and tag == 'mode' and run(eb, False, case)[0] != on: swapped += 1
            if any(x[0] for x in on + ob + ov):
                stopped += 1
                if stopped <= 4: print('%s case %d stopped: new %s, before %s, vendor %s' % (tag, k, *[next((x[0] for x in o if x[0]), '-') for o in (on, ob, ov)]))
            if on != ob:
                bad += 1
                if bad <= 4: print('%s case %d: new != before (call %d)' % (tag, k, next((i for i, (x, y) in enumerate(zip(on, ob)) if x != y), -1)))
                continue
            for i, name in enumerate(c[0] for c in case[1] if c[0] != 'rr'):
                if i >= len(on): break
                if on[i][3] != (on[i - 1][3] if i else 0): g += 1; break          # guard note in this call
                if i >= len(ov) or on[i][:3] != ov[i][:3]:
                    vbad += 1
                    if vbad <= 4:
                        d = [j for j, (p, q) in enumerate(zip(on[i][2], ov[i][2])) if p != q] if i < len(ov) else []
                        w = [(j, o, on[i][2][j][o], ov[i][2][j][o]) for j in d for o in range(len(on[i][2][j])) if on[i][2][j][o] != ov[i][2][j][o]][:4]
                        print('%s case %d call %d %s: new != vendor (result %s / %s, buffers %s %s)' % (tag, k, i, name, on[i][1], ov[i][1] if i < len(ov) else '-', d, w))
                    break
                calls[name] = calls.get(name, 0) + 1
            for nm in i_n:
                t = ins.setdefault(nm, [0, 0, 0]); t[0] += i_v.get(nm, 0); t[1] += i_b.get(nm, 0); t[2] += i_n[nm]
        print('%-5s: %d cases, %d differ (new vs before), %d stopped, %d != vendor, %d end at a guard note' % (tag, ncase, bad, stopped, vbad, g))
        rc |= bool(bad or vbad or stopped); guards += g
    for name in names:
        if name in calls:
            t = ins[name]; print('%-30s %6d calls == vendor == before; insns vendor %d, before %d, after %d' % (name, calls[name], t[0], t[1], t[2]))
        elif name in CHAIN_ONLY: print('%-30s frame run only (oracle_t41_vae_direct_1480.py --defog)' % name)
        elif not a.only: print('%-30s NOT TESTED' % name); rc = 1
    for nm, (lo, hi) in sorted(cov.rng.items()):
        print('cover %-30s %4d of %4d instructions of the previous body' % (nm, len(cov.hit[nm]), (hi - lo) // 4))
    if a.base_swaps_banks:
        print('BASE_O ran with the day and night bank exchanged (openimp #1504); with the banks as they are it differs from new in %d mode cases' % swapped)
        if not a.only and not swapped: print('--base-swaps-banks given, but BASE_O does not have the defect'); rc = 1
    print('oracle_t41_dfg_c:', 'FAIL' if rc else 'ok')
    sys.exit(1 if rc else 0)
