#!/usr/bin/env python3
# Added for openimp #1068 (2026-12-01): counts gain writes / value changes, stock vs built objects (tx-isp-t23.o, pre-strip).
"""#1068 AWB write cadence: stock tx-isp-t23.ko vs built ko(s) on the same noisy scene.
usage: cad.py <audit dir> <stock ko> <IQ bin> <built ko> [<built ko>...]"""
import sys, random, struct
AUD, OEM, IQ = sys.argv[1:4]; BUILT = sys.argv[4:]
sys.path.insert(0, AUD)
sys.argv = ['awb_emu.py', OEM, BUILT[0], IQ]
import awb_emu as E
def _ours_run(self, zones, ev):
    c, m = self.c, self.m
    c.w32(m.addr('regtrace_t23_source_ae_hlil_ev'), ev << 10)
    for z, (r, g, b, p) in enumerate(zones):
        c.w32(self.snap + 4 * z, r); c.w32(self.snap + 4 * (225 + z), g)
        c.w32(self.snap + 4 * (450 + z), b); c.w32(self.snap + 4 * (675 + z), p)
    fn = 'regtrace_t23_source_awb_hlil_work' if 'regtrace_t23_source_awb_hlil_work' in m.byname else 'regtrace_t23_awb_hlil_work_timed'
    c.call(fn, (0,))
    return (c.r32(m.addr('regtrace_t23_source_awb_last_rgain')), c.r32(m.addr('regtrace_t23_source_awb_last_bgain')), c.r32(m.addr('regtrace_t23_source_awb_hlil_ct')))
E.Ours.run = _ours_run
iq = open(IQ, 'rb').read()
W = lambda o: struct.unpack_from('<I', iq, o)[0]

def scenes(n, seed, noise, step_at=None):
    rnd = random.Random(seed); base = E.scene_zones('garden'); out = []
    for f in range(n):
        k = 1.0 if step_at is None or f < step_at else 1.25   # light change (rg up)
        z = []
        for (r, g, b, p) in base:
            nr = 1 + rnd.uniform(-noise, noise); nb = 1 + rnd.uniform(-noise, noise)
            z.append((int(r * k * nr), g, int(b * nb), p))
        out.append(z)
    return out

def run_stock(seq, ev):
    st = E.Stock(); c = st.c; writes = [0]; vals = []
    orig = c.regs_hw
    res = []
    last = None; changes = 0; calls = 0
    for z in seq:
        before = dict(c.regs_hw)
        c.regs_hw.pop(0x1804, None)
        a = st.run(z, ev)
        if 0x1804 in c.regs_hw: calls += 1
        else: c.regs_hw[0x1804] = before.get(0x1804, 0)
        g = c.regs_hw.get(0x1804, 0) & 0x3fff
        if g != last: changes += 1; last = g
    return calls, changes, g

def run_ours(ko, seq, ev):
    E.OURS = ko
    o = E.Ours(); m = o.m
    if 'regtrace_t23_awb_hlil_retarget_th' in m.byname:
        o.c.w32(m.addr('regtrace_t23_awb_hlil_retarget_th'), W(0x10f4))
    last = None; changes = 0
    for z in seq:
        g = o.run(z, ev)[0]
        if g != last: changes += 1; last = g
    return o.c.r32(m.addr('regtrace_t23_source_awb_hlil_updates')), changes, g

for noise in (0.005, 0.02, 0.05):
    for step in (None, 100):
        seq = scenes(200, 7, noise, step)
        s = run_stock(seq, 300)
        row = 'noise %.3f step %-4s | stock writes %3d value changes %3d end 0x%03x' % (noise, step, s[0], s[1], s[2])
        for ko in BUILT:
            u = run_ours(ko, seq, 300)
            row += ' | %s writes %3d changes %3d end 0x%03x' % (ko.split('/')[-4][:12], u[0], u[1], u[2])
        print(row, flush=True)
