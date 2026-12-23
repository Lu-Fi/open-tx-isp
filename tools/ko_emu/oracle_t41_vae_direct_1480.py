#!/usr/bin/env python3
"""oracle_t41_vae_direct_1480.py STOCK_T41_KO NEW_O [--base BASE_O] [--dumps DUMP ...] [--chain N] [--defog N]
   [--ratio R]                                                                                   (openimp #1480)

Proof for the direct-access translation (tools/t41_vae/directpath.py): the per-frame translated AE / defog
functions with plain loads/stores give the same results as before and as the vendor, at fewer instructions.
NEW_O / BASE_O: driver/t41/tx_isp_t41_recovered.c built with the Kbuild flags (new tree / tree before the change).
Our objects run at KSEG0 addresses (module, state blocks and stack: the guarded accessors reject anything below
0x80000000), the vendor ko as in oracle_t41_ae_tune.py.

1. --dumps (camera records of the #1259 debug build, see oracle_t41_ae_tune.py): every recorded tisp_ae_tune step
   runs in stock tisp_ae_tune (vendor ko) and in vae_tisp_ae_tune of NEW_O (and BASE_O); every word of AE state,
   bank, cache, info[2] and both weight-mean inputs must equal the camera's result.  Instructions per step.
2. --chain N: N random statistics frames (y_arr, AE histogram banks) on the state of the first dump record run
   through the whole per-frame chain vae_tisp_ae_calc_process (weight_mean, tune, ev alloc, fliker detect, sensor
   callbacks ...) of BASE_O and NEW_O, state carried over frame to frame; the module .data/.bss, state blocks and the
   return values must be equal.  Instructions per frame (also the vendor tisp_ae_calc_process on the same inputs,
   for the count only: vendor and our object keep their statics at different places).
3. --defog N: defog init with a random tuning block (same on both sides), then N frames of random defog statistics
   through vae_tisp_defog_process / vae_tisp_defog_interrupt_static (BASE_O vs NEW_O): every ISP register write
   (system_reg_write) and the module .data/.bss must be equal; vendor tisp_defog_process count on the same input.
Exit 1 on any difference, or when --ratio R is given and NEW_O costs more than R x the vendor per AE step."""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ko_emu
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE, UcError
from unicorn.mips_const import *
import oracle_t41_ae_tune as AT

K0 = 0x80000000
SP_PHYS, SP_SZ = 0x0e000000, 0x100000          # our stack: physical 0x0e000000.., used as KSEG0 0x8e0xxxxx
LOW_PHYS = 0x02000000                           # our state blocks: KSEG0 0x82000000..
KHEAP_PHYS, KHEAP_SZ = 0x03000000, 0x200000      # kmalloc for our object: KSEG0 0x83000000..
FLK_INFO, FLK_PARA = 0x10000, 0x13000            # fliker_info / fliker_para blocks (LOW +), as tisp_ae_init
CORE, SENS = 0x14000, 0x15000                    # g_ispcore stand-in: core + ch * 96 + 360 -> sensor block
LAY0 = {k: K0 | (LOW_PHYS + (v - AT.LOW)) for k, v in AT.LAY.items()}


class K0Emu(KoEmu):
    """KoEmu with the module's own symbols at KSEG0 addresses (code and data run through the CPU's KSEG0 window
    onto the physical layout of KoEmu); undefined symbols stay stubs."""
    shift = True     # False: vendor ko (no guards), own symbols stay at their physical layout

    def _symbols(self):
        KoEmu._symbols(self)
        if not self.shift:
            self.secbase_k0 = dict(self.secbase); return
        self.syms = [(n, None if a is None else (a | K0)) for n, a in self.syms]
        self.symaddr = {n: a | K0 for n, a in self.symaddr.items()}
        self.secbase_k0 = {i: b | K0 for i, b in self.secbase.items()}

    def setup_k0(self, regs):
        # no per-instruction Python hook by default (defog init runs ~10^8 instructions): stubs get a ranged hook,
        # counting() adds the counting hook for the measured calls only
        from unicorn import UC_HOOK_MEM_READ_UNMAPPED, UC_HOOK_MEM_WRITE_UNMAPPED
        self.uc.hook_add(UC_HOOK_CODE, self._on_code, begin=ko_emu.STUB, end=ko_emu.STUB + 0xffff)
        self.uc.hook_add(UC_HOOK_MEM_READ_UNMAPPED | UC_HOOK_MEM_WRITE_UNMAPPED, self._on_unmapped)
        self.cnt_h = None
        self.uc.mem_map(SP_PHYS, SP_SZ); self.uc.mem_map(LOW_PHYS, 0x20000); self.uc.mem_map(KHEAP_PHYS, KHEAP_SZ)
        self.kheap = K0 | KHEAP_PHYS
        self.regs = regs
        sw = self.symaddr.get('system_reg_write')
        if sw is not None:      # defined in the object (vendor ko): capture ISP register writes, return at once
            def hk(uc, addr, size, ud):
                regs.append((self.get_reg(UC_MIPS_REG_A0), self.get_reg(UC_MIPS_REG_A1)))
                self.set_reg(UC_MIPS_REG_V0, 0); self.set_reg(UC_MIPS_REG_PC, self.get_reg(UC_MIPS_REG_RA))
            self.uc.hook_add(UC_HOOK_CODE, hk, begin=sw, end=sw)
        sr = self.symaddr.get('system_reg_read')
        if sr is not None:
            def hr(uc, addr, size, ud):
                self.set_reg(UC_MIPS_REG_V0, getattr(self, 'rr', 0)); self.set_reg(UC_MIPS_REG_PC, self.get_reg(UC_MIPS_REG_RA))
            self.uc.hook_add(UC_HOOK_CODE, hr, begin=sr, end=sr)

    def counting(self, on):
        if on and self.cnt_h is None:
            def hk(uc, addr, size, ud): self.ninsn += 1
            self.cnt_h = self.uc.hook_add(UC_HOOK_CODE, hk)
        elif not on and self.cnt_h is not None:
            self.uc.hook_del(self.cnt_h); self.cnt_h = None

    def kcall(self, name, *args):
        pc = self.symaddr[name]
        sp = K0 | (SP_PHYS + SP_SZ - 0x1000)
        self.uc.context_restore(self._ctx0)       # #1825: clear stale delay-slot state of a faulted previous call
        for r in range(UC_MIPS_REG_0, UC_MIPS_REG_31 + 1): self.uc.reg_write(r, 0)
        for r, v in zip((UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3), args): self.set_reg(r, v & 0xffffffff)
        if len(args) > 4: self.write(sp + 16, struct.pack('<I', args[4] & 0xffffffff))
        self.set_reg(UC_MIPS_REG_SP, sp); self.set_reg(UC_MIPS_REG_RA, ko_emu.STUB); self.set_reg(UC_MIPS_REG_T9, pc)
        self.insns = 0; self.ninsn = 0; self.stop = None
        try:
            self.uc.emu_start(pc, ko_emu.STUB, count=self.max_insns)
        except UcError as ex:
            self.stop = self.stop or str(ex)
        if self.get_reg(UC_MIPS_REG_PC) != ko_emu.STUB and not self.stop: self.stop = 'max_insns'
        return self.get_reg(UC_MIPS_REG_V0), self.get_reg(UC_MIPS_REG_V1), self.ninsn, self.stop

    def data_image(self):
        """writable module data by symbol name (objects of two builds sit at different offsets); words that
        point into the module become symbol+offset; t41_bss_*: anonymous"""
        if not hasattr(self, '_dsyms'):
            st = self.elf.get_section_by_name('.symtab'); ds = []; allsym = []
            for sym in st.iter_symbols():
                sh = sym['st_shndx']
                if not isinstance(sh, int) or sh not in self.secbase or not sym.name: continue
                if sym['st_info']['type'] == 'STT_SECTION': continue
                a = self.secbase[sh] + sym['st_value']; allsym.append((a, sym.name))
                if self.elf.get_section(sh)['sh_flags'] & 1 and sym['st_info']['type'] == 'STT_OBJECT' and sym['st_size']:
                    ds.append((sym.name, a, sym['st_size']))
            self._dsyms = ds; self._all = sorted(allsym)
            self._lo = min(self.secbase.values()); self._hi = self.end
        import bisect
        keys = [a for a, _ in self._all]
        out = {}
        for n, a, sz in self._dsyms:
            b = bytes(self.uc.mem_read(a, sz)); ws = []
            for o in range(0, sz - sz % 4, 4):
                w = struct.unpack_from('<I', b, o)[0]; p = w & 0x1fffffff
                if (w & 0xe0000000) == K0 and self._lo <= p < self._hi:
                    j = bisect.bisect_right(keys, p) - 1
                    ws.append('%s+%d' % (self._all[j][1], p - self._all[j][0]))
                else: ws.append(w)
            out[n] = (tuple(ws), b[sz - sz % 4:])
        return out


def div64(em):
    x = em.get_reg(UC_MIPS_REG_A0) | em.get_reg(UC_MIPS_REG_A1) << 32; y = em.get_reg(UC_MIPS_REG_A2) | em.get_reg(UC_MIPS_REG_A3) << 32
    q = x // y if y else 0; return (q & 0xffffffff, q >> 32)
def kmalloc(em):
    n = (em.get_reg(UC_MIPS_REG_A0) + 15) & ~15; a = em.kheap; em.kheap += n
    em.write(a, b'\0' * n); return a
def regw(em):
    em.regs.append((em.get_reg(UC_MIPS_REG_A0), em.get_reg(UC_MIPS_REG_A1))); return 0
HLE = {'div64_u64': div64, 'printk': lambda e: 0, 'isp_printf': lambda e: 0, 'system_reg_write': regw,
       'system_reg_read': lambda e: getattr(e, 'rr', 0),
       'probe_kernel_read': lambda e: (e.write(e.get_reg(UC_MIPS_REG_A0), e.read(e.get_reg(UC_MIPS_REG_A1), e.get_reg(UC_MIPS_REG_A2))), 0)[1],
       'dma_cache_sync': lambda e: 0, '__kmalloc': kmalloc, 'vmalloc': kmalloc, 'vzalloc': kmalloc, 'kfree': lambda e: 0, 'vfree': lambda e: 0}


class VEmu(K0Emu):
    shift = False


def vendor_emu(path):
    e = VEmu(path, hle=dict(HLE, **{'_raw_spin_lock_irqsave': lambda e: 0, '_raw_spin_unlock_irqrestore': lambda e: 0,
                                     'complete': lambda e: 0}), max_insns=20_000_000, hooks=False)
    e.setup_k0([]); e.counting(True)
    ev = e.symaddr.get('tisp_event_push')
    if ev is not None:      # event queue: return at once (ours: the driver's adapter)
        def hk(uc, addr, size, ud):
            e.set_reg(UC_MIPS_REG_V0, 0); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
        e.uc.hook_add(UC_HOOK_CODE, hk, begin=ev, end=ev)
    return e


def ours(path):
    e = K0Emu(path, hle=HLE, max_insns=20_000_000, hooks=False); e.setup_k0([]); e.counting(True)
    e.init_image = e.data_image()      # data_diff compares only objects a run wrote (openimp #1861)
    return e


def relocate(b, rm):
    b = bytearray(b)
    for o in range(0, len(b) - 3, 4):
        w = struct.unpack_from('<I', b, o)[0]
        for a, n, la in rm:
            if a and a <= w < a + n: struct.pack_into('<I', b, o, la + (w - a)); break
    return bytes(b)


def blocks0(rec):
    h = AT.hdr(rec)
    rm = [(h[10], 2320, LAY0['par']), (h[11], 9752, LAY0['st']), (h[12], 452, LAY0['c2']), (h[14], 1672, LAY0['cache'])]
    return h, {k: relocate(AT.blk(rec, k), rm) for k in ('par', 'st', 'c2', 'cache', 'a2', 'a3')}


def load_state(e, pre):
    """dump record -> our object: blocks at LAY0, ae_info/ae_cache pointers, sensor_ctrl_main with our callbacks"""
    h, bl = blocks0(pre)
    e.write(LAY0['par'], b'\0' * 0x10000)
    for k, v in bl.items(): e.write(LAY0[k], v)
    e.write(LAY0['info'], struct.pack('<4I', LAY0['par'], LAY0['st'], LAY0['c2'], 0))
    ch = h[3]
    e.write(e.addr('ae_info') + 4 * ch, struct.pack('<I', LAY0['info']))
    e.write(e.addr('ae_cache') + 4 * ch, struct.pack('<I', LAY0['cache']))
    scm = bytearray(AT.blk(pre, 'scm'))
    for o, n in AT.SCM_FN.items(): struct.pack_into('<I', scm, o, e.addr('vae_' + n))
    e.write(e.addr('sensor_ctrl_main_storage'), bytes(scm))
    fi, fp = K0 | (LOW_PHYS + FLK_INFO), K0 | (LOW_PHYS + FLK_PARA)
    e.write(fi, b'\0' * 10864); e.write(fp, struct.pack('<4I', 20, 30, 14, 5))
    e.write(e.addr('fliker_info'), struct.pack('<I', fi)); e.write(e.addr('fliker_para'), struct.pack('<I', fp))
    core, sens = K0 | (LOW_PHYS + CORE), K0 | (LOW_PHYS + SENS)
    e.write(core, b'\0' * 0x1000); e.write(sens, b'\0' * 0x1000)
    for c in range(2): e.write(core + c * 96 + 360, struct.pack('<I', sens))
    e.write(e.addr('g_ispcore'), struct.pack('<I', core))
    for k, n in enumerate(('gib_info', 'blc_info')):     # per-channel module blocks (tisp_gib/blc_init), zeroed
        blk = K0 | (LOW_PHYS + 0x16000 + 0x2000 * k); e.write(blk, b'\0' * 0x2000)
        e.write(e.addr(n), struct.pack('<2I', blk, blk))
    return h, bl


def read_blocks(e, bl):
    return {k: e.read(LAY0[k], len(v)) for k, v in bl.items()}


def tune_step(e, pre):
    h, bl = load_state(e, pre)
    v0, v1, n, stop = e.kcall('vae_tisp_ae_tune', h[3], h[4], LAY0['a2'], LAY0['a3'], K0 | (SP_PHYS + 0x8000))
    return read_blocks(e, bl), n, stop


def part_dumps(a, vd, eo, eb):
    n = bad = 0; iv = io = ib = 0
    for path in a.dumps:
        for pre, post in AT.recs(path):
            if AT.hdr(pre)[0] != 0x39353241 or AT.hdr(post)[0] != 0x39353241: continue
            r, sout, _, _ = vd.run(pre); n += 1; iv += r.insns
            _, cam = blocks0(post)
            o, ni, stop = tune_step(eo, pre); io += ni
            d = [(k, i) for k in ('st', 'par', 'cache', 'c2', 'a2', 'a3') for i in range(0, len(cam[k]), 4) if o[k][i:i + 4] != cam[k][i:i + 4]]
            ds = AT.cmp(sout, post)
            if eb:
                ob, nb, stopb = tune_step(eb, pre); ib += nb
                d += [('base-' + k, i) for k in ob if ob[k] != o[k] for i in (0,)]
            if stop or r.stop or d or ds:
                bad += 1
                if bad <= 8: print('ae_tune %s seq %d: stop=%s/%s new!=camera %d stock!=camera %d %s' % (os.path.basename(path), AT.hdr(pre)[1], stop, r.stop, len(d), len(ds), d[:4]))
    if n:
        print('ae_tune: %d steps, %d differ; insns/step vendor %d, before %s, after %d (after/vendor %.2f)' % (
            n, bad, iv // n, ib // n if eb else '-', io // n, io / iv))
    return n, bad, (iv / n if n else 0), (io / n if n else 0)


def rnd_stats(rnd):
    return bytes(rnd.getrandbits(8) for _ in range(0x384)), b''.join(struct.pack('<I', rnd.randrange(0, 1 << 16)) for _ in range(0x838 // 4))


# written, never read: the guarded store kept it alive, with the direct store the compiler drops it (#1480)
ONLY_BASE = {'fliker_ae_stable'}
# vae_calls: entry counter of the register-form functions (vae_fn_enter), read by nothing in the driver; the
# functions rewritten into C (tx_isp_t41_ae_c.inc, openimp #539) do not count
IGNORE = ONLY_BASE | {'vae_calls'}


TPM_NAMES = ('dfg_tpm_cb', 'tpm_cb_storage')    # the defog PM table: tpm_cb_storage since openimp #1568


def pm_victims(img):
    """objects other than dfg_tpm_cb that hold a defog PM callback address (openimp #1503: with the 16-word table the
    three stores of tisp_defog_init at +120..+128 landed in the .bss objects behind it)"""
    return {n for n, (ws, tail) in img.items() if n not in TPM_NAMES and any(isinstance(w, str) and w.startswith('vae_tisp_defog_pm_') for w in ws)}


def data_diff(new, base, new0=None, base0=None):
    """names of the module objects that differ.  Not compared: IGNORE; dfg_tpm_cb (grew with #1503; part_defog checks
    its three callback words in NEW_O); in BASE_O (built before #1503) the objects the stray callback stores hit."""
    # objects the tree grew after BASE_O was built (t41_awb_diag_en, #1483) exist only in NEW_O: base code cannot
    # touch them and the AE code only reads them as module parameters (#1548)
    skip = IGNORE | set(TPM_NAMES) | pm_victims(base) | (set(new) - set(base))
    raw =sorted(n for n in set(new) | set(base) if n not in skip and _mask1502(n, new.get(n)) != _mask1502(n, base.get(n)))
    if new0 is None and base0 is None:
        return raw
    # openimp #1861: with the initial images (ours(): init_image) only objects that the run wrote on at least one side
    # are compared; the others differ only in their initial content (BASE_O is older than the tree) and are reported
    # as INFO by data_info(), never dropped silently
    keep = [n for n in raw if new.get(n) != new0.get(n) or base.get(n) != base0.get(n)]
    UNTOUCHED.update(set(raw) - set(keep))
    return keep


UNTOUCHED = set()


def data_info(part):
    """print and clear the objects data_diff left out because neither side wrote them (openimp #1861)"""
    if UNTOUCHED:
        print('%s: INFO %d objects differ between NEW_O and BASE_O only in their initial content (no side wrote them, not '
              'compared): %s' % (part, len(UNTOUCHED), ' '.join(sorted(UNTOUCHED)[:8]) + (' ...' if len(UNTOUCHED) > 8 else '')))
    UNTOUCHED.clear()


def _mask1502(name, v):
    """openimp #1502 (beyond vendor, user OK): api_ae_long_process no longer copies bins 0 and 1 of channel 1 (histogram
    bytes 1052..1059) into the neighbour block; a BASE_O built before it still does on random input, so those two words
    are not compared in vae_tisp_ae_hist.  Valid input (equal bins) is covered by part_hist (#1548)."""
    if name != 'vae_tisp_ae_hist' or not v: return v
    ws = list(v[0]); ws[263:265] = [0, 0]
    return (ws,) + tuple(v[1:])


def part_chain(a, eo, eb, vd):
    pre = next(p for p, q in AT.recs(a.dumps[0]) if AT.hdr(p)[0] == 0x39353241)
    rnd = random.Random(1480); frames = [rnd_stats(rnd) for _ in range(a.chain)]
    res = {}
    for tag, e in (('new', eo), ('base', eb)):
        if e is None: continue
        h, bl = load_state(e, pre); tot = 0; outs = []
        for y, hist in frames:
            e.write(e.addr('y_arr_storage'), y); e.write(e.addr('vae_tisp_ae_hist'), hist)
            v0, v1, n, stop = e.kcall('vae_tisp_ae_calc_process', h[3], 0, 0, 0, K0 | (SP_PHYS + 0x8000))
            tot += n
            if stop: print('chain %s: stop %s' % (tag, stop)); return 1
            outs.append((v0, v1, read_blocks(e, bl), e.data_image()))
        res[tag] = (tot, outs)
    vend = 0
    if vd is not None:     # vendor count on the same inputs
        ve = vd.e
        for y, hist in frames:
            h, blocks, info, log = AT.inputs(pre)
            ve.write(AT.LOW, b'\0' * 0x10000)
            for k, v in blocks.items(): ve.write(AT.LAY[k], v)
            ve.write(AT.LAY['info'], info)
            ve.write(ve.addr('ae_info') + 4 * h[3], struct.pack('<I', AT.LAY['info']))
            ve.write(ve.addr('y_arr'), y); ve.write(ve.addr('tisp_ae_hist'), hist)
            scm = bytearray(AT.blk(pre, 'scm'))
            for o, n in AT.SCM_FN.items(): struct.pack_into('<I', scm, o, ve.addr(n))
            ve.write(ve.addr('sensor_ctrl_main'), bytes(scm))
            ve.write(ve.addr('ae_cache') + 4 * h[3], struct.pack('<I', AT.LAY['cache']))
            if not getattr(ve, 'k1480', 0):
                ve.uc.mem_map(AT.LOW + 0x10000, 0x20000); ve.k1480 = 1
                ve.hle.update({'_raw_spin_lock_irqsave': lambda e: 0, '_raw_spin_unlock_irqrestore': lambda e: 0,
                               'printk': lambda e: 0, 'isp_printf': lambda e: 0, 'complete': lambda e: 0})
                for fn in ('system_reg_write', 'system_reg_read', 'tisp_event_push'):    # MMIO, event queue: return at once
                    def hk(uc, addr, size, ud):
                        ve.set_reg(UC_MIPS_REG_V0, 0); ve.set_reg(UC_MIPS_REG_PC, ve.get_reg(UC_MIPS_REG_RA))
                    if fn in ve.symaddr: ve.uc.hook_add(UC_HOOK_CODE, hk, begin=ve.addr(fn), end=ve.addr(fn))
            X = AT.LOW + 0x10000
            ve.write(X, b'\0' * 0x20000); ve.write(X + FLK_PARA - 0x10000, struct.pack('<4I', 20, 30, 14, 5))
            ve.write(ve.addr('fliker_info'), struct.pack('<I', X)); ve.write(ve.addr('fliker_para'), struct.pack('<I', X + FLK_PARA - 0x10000))
            core, sens = X + CORE - 0x10000, X + SENS - 0x10000
            for c in range(2): ve.write(core + c * 96 + 360, struct.pack('<I', sens))
            ve.write(ve.addr('g_ispcore'), struct.pack('<I', core))
            for k, n in enumerate(('gib_info', 'blc_info')):
                ve.write(ve.addr(n), struct.pack('<2I', X + 0x6000 + 0x2000 * k, X + 0x6000 + 0x2000 * k))
            r = ve.call('tisp_ae_calc_process', h[3]); vend += r.insns
            if r.stop: print('chain vendor: stop %s' % r.stop)
            break   # state of the vendor's own statics (ae_cache rodata table) is not carried: one frame only
    bad = 0
    if 'base' in res:
        for i, (x, y) in enumerate(zip(res['new'][1], res['base'][1])):
            dd = data_diff(x[3], y[3], eo.init_image, eb.init_image)
            if x[:3] != y[:3] or dd:
                bad += 1
                if bad <= 4:
                    print('chain frame %d: new != before (ret %s/%s, blocks %s, data %s)' % (
                        i, x[:2], y[:2], [k for k in x[2] if x[2][k] != y[2][k]], dd))
    data_info('chain')
    nf = a.chain
    print('chain: %d frames, %d differ; insns/frame before %s, after %d%s' % (
        nf, bad, res['base'][0] // nf if 'base' in res else '-', res['new'][0] // nf,
        ', vendor (frame 1) %d' % vend if vend else ''))
    return bad


TP = 0x100000                                    # tuning bin payload (LOW +): day = +64, night = day + header[52]


def load_bin(e, path, names=('tparamsP_storage', 'tparams_day_storage', 'tparams_night_storage')):
    b = open(path, 'rb').read()
    e.uc.mem_map(LOW_PHYS + TP, (len(b) + 0xffff) & ~0xffff)
    day = K0 | (LOW_PHYS + TP + 64); night = day + struct.unpack_from('<I', b, 52)[0]
    e.write(K0 | (LOW_PHYS + TP), b)
    for n, v in zip(names, (day, day, night)):
        e.write(e.addr(n), struct.pack('<I', v))


def part_defog(a, eo, eb, vk):
    rnd = random.Random(14800); par = struct.pack('<2I', 2880, 1620) + bytes(0x1ff8)
    stats = [bytes(rnd.getrandbits(8) for _ in range(2048)) for _ in range(a.defog)]
    res = {}
    for tag, e in (('new', eo), ('base', eb)):
        if e is None: continue
        load_bin(e, a.bin)
        pa = K0 | (LOW_PHYS + 0x8000); e.write(pa, par); e.regs.clear(); tot = 0; outs = []
        e.counting(False); mi = e.max_insns; e.max_insns = 2_000_000_000
        v0, _, n, stop = e.kcall('vae_tisp_defog_init', 0, pa, 0, 0, K0 | (SP_PHYS + 0x8000))
        e.counting(True); e.max_insns = mi
        if stop: print('defog %s init stop %s' % (tag, stop)); return 1
        info = struct.unpack('<I', e.read(e.addr('dfg_bss') + 240, 4))[0]
        buf, dma = struct.unpack('<2I', e.read(info + 4, 8))      # statistics DMA: virtual buffer, bus address
        for k, s in enumerate(stats):    # the hardware fills the two 2048-byte halves in turn (reg 0xc2b4)
            e.write(buf + 2048 * (k & 1), s); e.rr = dma + 2048 * (k & 1)
            e.regs.clear()
            v0, v1, n1, stop = e.kcall('vae_tisp_defog_interrupt_static', 0, 0, 0, 0, K0 | (SP_PHYS + 0x8000))
            v0, v1, n2, stop2 = e.kcall('vae_tisp_defog_process', 0, 0, 0, 0, K0 | (SP_PHYS + 0x8000))
            if stop or stop2: print('defog %s: stop %s %s' % (tag, stop, stop2)); return 1
            tot += n1 + n2; outs.append((v0, list(e.regs), e.data_image()))
        res[tag] = (tot, outs)
    bad = 0
    # openimp #1503: the three PM callbacks must sit in dfg_tpm_cb (+120..+128) and nowhere else
    img = res['new'][1][-1][2]; cb = img.get('dfg_tpm_cb', img.get('tpm_cb_storage', ((), b'')))[0]
    if pm_victims(img) or list(cb[30:33]) != ['vae_tisp_defog_pm_get_regsize+0', 'vae_tisp_defog_pm_suspend+0', 'vae_tisp_defog_pm_resume+0']:
        print('defog: PM callbacks outside dfg_tpm_cb in %s, table words 30..32 %s (openimp #1503)' % (sorted(pm_victims(img)), list(cb[30:33]))); bad += 1
    if 'base' in res and pm_victims(res['base'][1][-1][2]):
        print('defog: BASE_O is from before openimp #1503 (PM callbacks in %s): those objects and dfg_tpm_cb are not compared' % sorted(pm_victims(res['base'][1][-1][2])))
    if 'base' in res:
        for i, (x, y) in enumerate(zip(res['new'][1], res['base'][1])):
            dd = data_diff(x[2], y[2], eo.init_image, eb.init_image)
            if x[:2] != y[:2] or dd:
                bad += 1
                if bad <= 4: print('defog frame %d: new != before (regs %d/%d, data %s)' % (i, len(x[1]), len(y[1]), dd[:6]))
    data_info('defog')
    if vk is not None:      # vendor: same bin, statistics and DMA halves; register writes compared with ours
        e = vk; load_bin(e, a.bin, names=('tparamsP', 'tparams_day', 'tparams_night'))
        pa = K0 | (LOW_PHYS + 0x8000); e.write(pa, par); e.counting(False); mi = e.max_insns; e.max_insns = 2_000_000_000
        v0, _, n, stop = e.kcall('tisp_defog_init', 0, pa, 0, 0)
        e.counting(True); e.max_insns = mi
        info = struct.unpack('<I', e.read(e.addr('defog_info'), 4))[0]
        buf, dma = struct.unpack('<2I', e.read(info + 4, 8)); tot = 0; vregs = []
        for k, s in enumerate(stats):
            e.write(buf + 2048 * (k & 1), s); e.rr = dma + 2048 * (k & 1); e.regs.clear()
            _, _, n1, st1 = e.kcall('tisp_defog_interrupt_static', 0, 0, 0, 0)
            _, _, n2, st2 = e.kcall('tisp_defog_process', 0, 0, 0, 0)
            if stop or st1 or st2: print('defog vendor: stop %s %s %s' % (stop, st1, st2)); break
            tot += n1 + n2; vregs.append(list(e.regs))
        res['vendor'] = (tot, vregs)
        vd = sum(1 for x, y in zip(res['new'][1], vregs) if x[1] != y)
        print('defog: vendor %d insns/frame, register writes differ from ours in %d of %d frames' % (tot // a.defog, vd, len(vregs)))
        bad += vd
    nreg = sum(len(o[1]) for o in res['new'][1])
    print('defog: %d frames, %d differ, %d register writes; insns/frame before %s, after %d' % (
        a.defog, bad, nreg, res['base'][0] // a.defog if 'base' in res else '-', res['new'][0] // a.defog))
    return bad


if __name__ == '__main__':
    ap = argparse.ArgumentParser(); ap.add_argument('ko'); ap.add_argument('new'); ap.add_argument('--base')
    ap.add_argument('--dumps', nargs='*', default=[]); ap.add_argument('--chain', type=int, default=0)
    ap.add_argument('--defog', type=int, default=0); ap.add_argument('--ratio', type=float, default=0)
    ap.add_argument('--bin', help='T41 tuning bin (sensor .bin of the camera) for --defog')
    a = ap.parse_args()
    eo = ours(a.new); eb = ours(a.base) if a.base else None
    vd = AT.Vend(a.ko) if (a.dumps or a.chain) else None
    rc = 0
    if a.dumps:
        n, bad, iv, io = part_dumps(a, vd, eo, eb)
        rc |= bool(bad or not n) or bool(a.ratio and io > a.ratio * iv)
    if a.chain and a.dumps:
        rc |= bool(part_chain(a, eo, eb, vd))
    if a.defog:
        rc |= bool(part_defog(a, eo, eb, vendor_emu(a.ko)))
    print('oracle_t41_vae_direct_1480:', 'FAIL' if rc else 'ok')
    sys.exit(1 if rc else 0)
