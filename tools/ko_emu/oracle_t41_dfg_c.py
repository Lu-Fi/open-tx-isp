#!/usr/bin/env python3
"""oracle_t41_dfg_c.py STOCK_T41_KO NEW_O --base BASE_O [--n N] [--list FILE]            (openimp #539 / #1480)

Proof for the T41 defog functions rewritten into readable C (driver/t41/tx_isp_t41_dfg_c.inc).
NEW_O: tx_isp_t41_recovered.o of the tree with the rewrite; BASE_O: the same object built before the rewrite (every
defog function still the instruction-by-instruction translation of the vendor module).  Emulators as in
oracle_t41_vae_direct_1480.py.  Each function listed in tools/t41_vae/c_functions_dfg.txt that has a case generator
here runs N random cases in the vendor module (stock function), BASE_O and NEW_O (register-form entry vae_<name>):
the result word (where the function has one), the output buffers and, for the functions that work on the channel's
defog block (tisp_defog_get_data, _update_trans_k, _ev_update; the calls of one case carry the state), the info,
tuning and work blocks must be equal in all three.  A case in which our side counts a guard note (divide by zero:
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

K0 = D.K0; LOW = K0 | D.LOW_PHYS; CSP = K0 | (D.SP_PHYS + 0x8000); VSP = K0 | (D.SP_PHYS + D.SP_SZ - 0x1000); M32 = 0xffffffff
BA, BB, BC, OUT = LOW + 0x1000, LOW + 0x2000, LOW + 0x3000, LOW + 0x4000        # argument buffers
INFO, PAR, WORK, REC = LOW + 0x5000, LOW + 0x6000, LOW + 0x8000, LOW + 0xa000   # defog block of the channel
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


CASES = [('cmp', c_cmp, 1), ('max', c_max, 1), ('f9', c_f9, 1), ('f25', c_f25, 1), ('itp', c_itp, 2), ('str', c_str, 2), ('pm', c_pm, 1), ('state', c_state, 2)]
RESULT = {'dfg_array_cmp', 'tisp_defog_api_set_strength', 'tisp_defog_api_get_strength', 'tisp_defog_ev_update', 'tisp_defog_pm_get_regsize'}


def run(e, vendor, case):
    writes, calls, reads = case; out = []; ins = {}
    for a, b in writes:
        if a == 'info':
            e.write((e.addr('defog_info') if vendor else e.addr('dfg_bss') + 240), struct.pack('<2I', 0, 0))
            e.write((e.addr('defog_info') if vendor else e.addr('dfg_bss') + 240) + 4 * b, struct.pack('<I', INFO))
        else: e.write(a, b)
    if not vendor: e.write(e.addr('vae_faults'), b'\0' * 4)
    for name, regs, stack in calls:
        regs = list(regs) + [0] * (4 - len(regs))
        if vendor:
            for k, w in enumerate(stack): e.write(VSP + 16 + 4 * k, struct.pack('<I', w))
            v0, _, n, stop = e.kcall(name, *regs); f = 0
        else:
            for k, w in enumerate(stack): e.write(CSP + 16 + 4 * k, struct.pack('<I', w))
            v0, _, n, stop = e.kcall('vae_' + name, *regs, CSP)
            f = struct.unpack('<I', e.read(e.addr('vae_faults'), 4))[0]
        ins[name] = ins.get(name, 0) + n
        out.append((stop, v0 if name in RESULT else 0, tuple(bytes(e.read(a, n)) for a, n in reads), f))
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
    ap.add_argument('--list', default=os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 't41_vae', 'c_functions_dfg.txt'))
    a = ap.parse_args()
    names = [l.strip() for l in open(a.list) if l.strip() and not l.startswith('#')]
    eo = D.ours(a.new); eb = D.ours(a.base); ve = D.vendor_emu(a.ko); cov = Cover(eb, names)
    rc = 0; calls = {}; ins = {}; guards = 0
    for tag, gen, mul in CASES:
        if a.only and tag not in a.only.split(','): continue
        rnd = random.Random(sum(map(ord, tag)) * 7919); bad = vbad = stopped = g = 0
        for k in range(a.n * mul):
            case = gen(rnd)
            on, i_n = run(eo, False, case); ob, i_b = run(eb, False, case); ov, i_v = run(ve, True, case)
            if any(x[0] for x in on + ob + ov): stopped += 1
            if on != ob:
                bad += 1
                if bad <= 4: print('%s case %d: new != before (call %d)' % (tag, k, next((i for i, (x, y) in enumerate(zip(on, ob)) if x != y), -1)))
                continue
            for i, (name, _, _) in enumerate(case[1]):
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
        print('%-5s: %d cases, %d differ (new vs before), %d stopped, %d != vendor, %d end at a guard note' % (tag, a.n * mul, bad, stopped, vbad, g))
        rc |= bool(bad or vbad or stopped); guards += g
    for name in names:
        if name in calls:
            t = ins[name]; print('%-30s %6d calls == vendor == before; insns vendor %d, before %d, after %d' % (name, calls[name], t[0], t[1], t[2]))
        elif name in CHAIN_ONLY: print('%-30s frame run only (oracle_t41_vae_direct_1480.py --defog)' % name)
        elif not a.only: print('%-30s NOT TESTED' % name); rc = 1
    for nm, (lo, hi) in sorted(cov.rng.items()):
        print('cover %-30s %4d of %4d instructions of the previous body' % (nm, len(cov.hit[nm]), (hi - lo) // 4))
    print('oracle_t41_dfg_c:', 'FAIL' if rc else 'ok')
    sys.exit(1 if rc else 0)
