#!/usr/bin/env python3
"""oracle_t41_dev1906.py STOCK_T41_KO OURS_O [--bin SENSOR_T41_BIN] [--only case,..] [--n 60] [--show]

openimp #1906: the T41 functions whose automatic oracle said DEVIATION because the generated state had no parameter
block, no heap object or a user-range pointer (stock faults there, ours refuses).  Here both sides run on a valid
object graph in KSEG0, stock (tx-isp-t41.ko a7149dfe) vs our -fno-inline object:
  blc gib gamma hldc mdns wdr lce   tisp_<block>_init with its real callees, on a random or real (--bin) IQ block
  procinit                          tisp_wdr_process_init, every subset of already allocated blocks
  dpc                               tisp_dpc_init, then tisp_dpc_gain_interp(ch, long / short) at random gains
  clm                               tisp_clm_pm_resume after tisp_clm_init
  isr                               isp_vic_interrupt_service_routine: status words, masks, ae_kthread_num 0 / 1 / 2
Compared: the ISP register state after the call, the allocations (size, order) and their content, the IQ block, the
hook table tpm_cb (by function name), the irq / event registrations and, for isr, the call log and the counters.
Differences that are ours on purpose are named in intended().  Return values are compared where the stock one is defined (tisp_wdr_process_init returns the last pointer in stock).
Exit 0 = all equal.  Nothing of the vendor module is stored here."""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_V1

M = 0xffffffff
LOW, KS0, WIN = 0x01000000, 0x81000000, 0x200000
RND = ("blc", "gib", "gamma", "hldc")          # blocks stock runs on any parameter bytes
PAR, ARG, OBJ, ARENA = KS0, KS0 + 0x30000, KS0 + 0x40000, KS0 + 0x80000
PARSZ, BANK, BANKSZ = 0x18188, KS0 + 0x50000, 126984
A = (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)
u32 = lambda b, o=0: struct.unpack_from("<I", b, o)[0]


class Side:
    def __init__(self, path, ours):
        self.e = e = KoEmu(path, max_insns=3_000_000); self.ours = ours
        e.uc.mem_map(LOW, WIN); self.log = []; self.regs = {}; self.wr = []; self.allocs = []
        self.fname = {}
        for s in e.elf.get_section_by_name(".symtab").iter_symbols():
            if s["st_info"]["type"] == "STT_FUNC" and s.name in e.symaddr: self.fname.setdefault(e.symaddr[s.name], s.name)
        alloc, nop = self.h_alloc, (lambda *_: 0)
        for n in ("private_kmalloc", "private_vmalloc", "__kmalloc", "vmalloc", "kmem_cache_alloc"): self.trap(n, alloc)
        self.trap("private_dma_alloc_coherent", nop)
        self.trap("system_reg_write", self.h_wr); self.trap("system_reg_read", lambda a, *_: self.regs.get(a, self.dflt(a)))
        self.trap("system_irq_func_set", lambda a, b, c, d: self.log.append(("irq", a, b, self.fname.get(c, c))))
        self.trap("tisp_event_set_cb", lambda a, b, c, d: self.log.append(("event", a, b, self.fname.get(c, c))))
        for n in ("private_kfree", "private_vfree", "kfree", "vfree"): self.trap(n, lambda a, *_: self.log.append(("free", a)))
        for n in ("isp_printf", "printk", "t41_note", "private_raw_mutex_init", "__mutex_init", "private_spin_lock_init", "mutex_lock", "mutex_unlock",
                  "private_mutex_lock", "private_mutex_unlock", "_raw_spin_lock_irqsave", "_raw_spin_unlock_irqrestore",
                  "__private_spin_lock_irqsave", "private_spin_unlock_irqrestore", "private_dma_cache_sync", "t41_heapwatch_mark",
                  "msleep", "private_msleep", "warn_slowpath_null", "cancel_work_sync", "_raw_spin_lock", "_raw_spin_unlock"): self.trap(n, nop)
        for n in ("private_complete", "complete"): self.trap(n, lambda a, *_: self.log.append(("complete", self.sym(a))))
        for n in ("queue_work_on", "private_queue_work_on"): self.trap(n, lambda a, b, c, d: self.log.append(("queue",)))
        self.trap("vic_mdma_irq_function", lambda a, b, c, d: self.log.append(("mdma", a, b, c)))
        self.trap("private_gpio_direction_output", lambda a, b, c, d: self.log.append(("gpio", a, b)))

    def trap(self, name, fn):
        e = self.e
        def h(emu):
            r = fn(*[emu.get_reg(x) for x in A])
            return ((r if isinstance(r, int) else 0) & M, emu.get_reg(UC_MIPS_REG_V1))
        e.hle[name] = h
        if name in e.symaddr: e.stubname[e.symaddr[name]] = name
    def sym(self, a):
        """name the completion by the object that starts there"""
        for n in ("fs_work_comp", "fs_work_comp_storage", "globe_wait_attr", "ae_process_comp"):
            if n in self.e.symaddr and 0 <= a - self.e.symaddr[n] < 16: return n.replace("_storage", "")
        return a
    def dflt(self, a): return (a * 2654435761 ^ self.seed) & M if self.rnd_regs else 0
    def h_wr(self, a, v, *_): self.regs[a] = v; self.wr.append((a, v))
    def h_alloc(self, n, *_):
        a = self.ptr; self.ptr += (n + 63) & ~63; self.e.write(a, b"\xa5" * n); self.allocs.append((a, n)); return a
    def sec(self, name, off): return [b for i, b in self.e.secbase.items() if self.e.elf.get_section(i).name == name][0] + off
    def bss(self, off): return self.sec(".bss", off)
    def data(self, off): return self.sec(".data", off)
    def reset(self, seed, par, rnd_regs=False):
        """module data back to the load image, new heap, new IQ block"""
        e = self.e
        if not hasattr(self, "img"):
            self.img = [(b, bytes(e.uc.mem_read(b, e.elf.get_section(i)["sh_size"]))) for i, b in e.secbase.items()
                        if e.elf.get_section(i)["sh_flags"] & 1 and e.elf.get_section(i)["sh_size"]]
        for b, d in self.img: e.uc.mem_write(b, d)
        self.seed = seed; self.rnd_regs = rnd_regs; self.ptr = ARENA; self.log = []; self.regs = {}; self.wr = []; self.allocs = []
        e.write(KS0, b"\0" * WIN); e.write(PAR, par)
        e.write(e.addr("tparamsP_storage" if self.ours else "tparamsP"), struct.pack("<2I", PAR, 0))
    def state(self, skip=()):
        e = self.e
        tpm = e.read(e.addr("tpm_cb_storage" if self.ours else "tpm_cb"), 348)
        return {"regs": dict(self.regs), "log": list(self.log), "sizes": [n for _, n in self.allocs],
                "heap": [e.read(a, n) for a, n in self.allocs], "par": e.read(PAR, PARSZ),
                "tpm": [self.fname.get(u32(tpm, o), u32(tpm, o)) for o in range(0, 348, 4)]}


def call(s, fn, *a, stack=()):
    r = s.e.call(fn, *a, stack_args=stack)
    if r.stop: raise RuntimeError("%s %s: stopped: %s" % ("ours" if s.ours else "stock", fn, r.stop))
    return r.v0


def diff(v, o, ign=()):
    out = []
    for k in v:
        if k in ign or v[k] == o[k]: continue
        if k == "regs":
            for a in sorted(set(v[k]) | set(o[k])):
                if v[k].get(a) != o[k].get(a): out.append("reg %#x stock %s ours %s" % (a, *[("%#x" % x[k][a]) if a in x[k] else "-" for x in (v, o)]))
        elif k in ("par", "heap", "vic", "vregs", "err"):
            for i, (x, y) in enumerate(zip(v[k], o[k]) if k == "heap" else [(v[k], o[k])]):
                b = [j for j in range(min(len(x), len(y))) if x[j] != y[j]]
                if b: out.append("%s %d: %d bytes, first +%#x stock %#x ours %#x" % (k, i, len(b), b[0], x[b[0]], y[b[0]]))
        else: out.append("%s stock %s ours %s" % (k, *[str(x[k])[:300] for x in (v, o)]))
    return out


NOSRC = [0]


def intended(name, p, v, o):
    """ours on purpose (docs/BEYOND_VENDOR.md #1906), taken out only when it is exactly this:
    mdns: TOP bypass bit 13 set and no register trigger (0xf004 / 0xf008) before the DMA buffers exist; a block without any
          MDNS parameters is refused;  lce: TOP bypass bit 21 set, state word +0x58fc = 4 (curve not run yet), statistics
          handled by our frame worker, not by event 14;
    isr: no unmasked status bit (both acknowledge words written as 0): stock returns 1, ours 0 (openimp #2747)"""
    if "stop" in v or "stop" in o: return
    if name == "isr" and v["ret"] == 1 and v["vregs"][0x1f0:0x1f8] == bytes(8):
        v["ret"] = 0; NOSRC[0] += 1
    if name == "mdns":
        if o["ret"] == M - 21 and not any(p[0x13f00:0x13f00 + 1562]): o.update(v); return
        if o["regs"].get(0x40) == 1 << 13 and v["regs"].get(0xf004) == 1 and v["regs"].get(0xf008) == 1 and not {0xf004, 0xf008} & set(o["regs"]):
            del o["regs"][0x40], v["regs"][0xf004], v["regs"][0xf008]
    if name == "lce" and o["regs"].get(0x40) == 1 << 21 and ("event", 0, 14, "tisp_lce_process") in v["log"] and o["heap"][0][0x58fc:0x5900] == b"\4\0\0\0":
        del o["regs"][0x40]; v["log"].remove(("event", 0, 14, "tisp_lce_process"))
        v["heap"][0] = v["heap"][0][:0x58fc] + b"\4" + v["heap"][0][0x58fd:]


def sites(e, fn):
    """addresses of the calls and non-stack stores of one function (instruction mutants: replaced by a nop)"""
    sz = [y["st_size"] for y in e.elf.get_section_by_name(".symtab").get_symbol_by_name(fn) if y["st_size"]][0]; a = e.symaddr[fn]
    ws = struct.unpack("<%dI" % (sz // 4), e.uc.mem_read(a, sz & ~3))
    return [a + 4 * i for i, w in enumerate(ws) if (w >> 26 in (0x28, 0x29, 0x2b) and w >> 21 & 31 != 29) or w >> 26 == 3 or (w >> 26 == 0 and w & 63 == 9)]


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("stock"); ap.add_argument("ours"); ap.add_argument("--bin"); ap.add_argument("--only"); ap.add_argument("--mutants", type=int, default=0)
    ap.add_argument("--n", type=int, default=60); ap.add_argument("--show", type=int, default=3); ap.add_argument("--seed", type=int, default=1906)
    o = ap.parse_args(); V, O = Side(o.stock, 0), Side(o.ours, 1)
    banks = []                                                     # (name, live parameter block): the banks of every --bin, copied like stock
    for f in (o.bin or "").split(","):
        if not f: continue
        d = open(f, "rb").read(); day, night = 64, 64 + u32(d, 52)
        for nm, off in (("day", day), ("night", night)):
            for wdr in (0, 1):
                V.reset(0, b"\0" * PARSZ); V.e.write(BANK, d[off:off + BANKSZ]); call(V, "tisp_params_copy", 0, BANK, wdr, stack=(0,))
                banks.append(("%s:%s:%d" % (os.path.basename(f), nm, wdr), V.e.read(PAR, PARSZ)))
    bad = 0
    def par(r, i):
        if banks and i < len(banks): return banks[i][1]
        return bytes(r.randrange(256) for _ in range(PARSZ))
    sizes = ((2880, 1620), (1920, 1080), (2560, 1440), (2304, 1296), (640, 360), (1280, 720), (3840, 2160))
    def init(fn, post=None):
        def one(r, i, s, p, wh, mode):
            s.reset(i, p, rnd_regs=True)
            s.e.write(ARG, struct.pack("<3I", *wh, mode) + bytes(0x94)); s.e.write(ARG + 120, struct.pack("<I", i & 1))
            v = call(s, fn, 0, ARG); d = s.state(); d = {"ret": v, **d}
            if fn == "tisp_wdr_init": d["frame"] = s.e.read(s.e.addr("FrameSize") if s.ours else s.bss(16232), 10) + s.e.read(s.e.addr("WDRMODE") if s.ours else s.bss(16200), 1)
            return d
        return one
    cases = {k: init("tisp_%s_init" % k) for k in ("blc", "gib", "gamma", "hldc", "mdns", "wdr", "lce")}
    slots = ("wdr_sum_block", "maxvalue_short_last", "rate_long_last", "maxvalue_short", "rate_long", "sum_block_long", "sum_block_short", "hist_short")
    sl = {0: [V.bss(16168 - 4 * i) for i in range(8)], 1: [O.e.addr(n) for n in slots]}
    def procinit(r, i, s, p, wh, mode):
        s.reset(i, p)
        for b, a in enumerate(sl[s.ours]): s.e.write(a, struct.pack("<I", 0x81fff000 + b * 16 if i >> b & 1 else 0))
        ret = call(s, "tisp_wdr_process_init")
        if s.ours and ret: raise RuntimeError("ours returns %d" % ret)
        return {"slots": [u32(s.e.read(a, 4)) for a in sl[s.ours]], "sizes": [n for _, n in s.allocs], "log": list(s.log)}
    def dpc(r, i, s, p, wh, mode):
        s.reset(i, p); s.e.write(ARG, struct.pack("<3I", *wh, mode) + bytes(0x94)); call(s, "tisp_dpc_init", 0, ARG)
        q = random.Random(i); info = s.allocs[0][0]
        for bank in (0, 1):
            s.e.write(info + 12 + 4 * bank, struct.pack("<I", q.choice((0, 0x10000, q.randrange(0x140000), q.randrange(0x40000)))))
        ret = [call(s, "tisp_dpc_gain_interp", 0, bank) for bank in (0, 1)]; d = s.state(); d["ret"] = ret
        return d
    def clm(r, i, s, p, wh, mode):
        s.reset(i, p); call(s, "tisp_clm_init", 0); s.regs, s.wr = {}, []
        cur = OBJ; s.e.write(cur, struct.pack("<I", OBJ + 64))
        return {"ret": call(s, "tisp_clm_pm_resume", 0, cur), "regs": dict(s.regs), "wr": list(s.wr), "cur": s.e.read(cur, 4)}
    st = {0: ((V.bss(5568), V.data(7920), V.bss(5560), V.bss(5576)), V.bss(5596)),
          1: ((O.e.addr("ev_last"), O.e.addr("tgain_last"), O.e.addr("sev_last"), O.e.addr("stgain_last")), O.e.addr("force_triger"))} if "tisp_bypass_update" in O.e.symaddr else None
    def bypass(r, i, s, p, wh, mode):
        s.reset(i, p); q = random.Random(i); keep = {}
        for a in st[s.ours][0]: s.e.write(a, struct.pack("<2I", q.getrandbits(32), q.getrandbits(32)))
        names = ("tisp_long_ev_update", "tisp_long_tgain_update", "tisp_ct_update", "tisp_short_ev_update", "tisp_short_tgain_update")
        for n in names: s.trap(n, lambda a, b, c, d, n=n: s.log.append((n, a, c, d, s.e.read(st[s.ours][1], 1)[0])))
        call(s, "tisp_bypass_update", i & 1, 0)
        for n in names: del s.e.stubname[s.e.symaddr[n]]
        return {"log": list(s.log), "force": s.e.read(st[s.ours][1], 1)}
    def isr(r, i, s, p, wh, mode):
        s.reset(i, p); q = random.Random(i); e = s.e; vic, rg = OBJ, OBJ + 0x1000
        e.write(vic, bytes(q.randrange(256) for _ in range(0x500)))
        e.write(vic + 0x90, struct.pack("<I", 33)); e.write(vic + 0xe8, struct.pack("<I", rg)); e.write(vic + 0x10c, struct.pack("<I", vic))
        e.write(vic + 0x400, struct.pack("<I", 0))
        bits = lambda: q.choice((0, 1 << q.randrange(32), 0x11, 0x10, 1, q.getrandbits(32)))
        e.write(rg, struct.pack("<128I", *[q.getrandbits(32) for _ in range(128)]))
        e.write(rg + 0x1e0, struct.pack("<4I", bits(), q.choice((0, 1, 2, 3, 8, q.getrandbits(32))), q.choice((0, 0, q.getrandbits(32))), q.choice((0, 0, q.getrandbits(32)))))
        kt = {n: q.randrange(k) for n, k in (("ae_kthread_num", 3), ("ae_process_end_flag", 2), ("vic_start_flag", 2))}
        for n, v in kt.items(): e.write(e.symaddr.get(n) or OBJ + 0x3000, struct.pack("<B" if n != "ae_kthread_num" else "<I", v))
        g = e.addr("globe_wait_attr"); e.write(g, struct.pack("<I", q.randrange(2)))
        e.write(e.addr("t41_vic_err") if s.ours else s.bss(72), b"\0" * 52)
        ret = call(s, "isp_vic_interrupt_service_routine", vic, q.choice((33, 33, 33, 34)), 0)
        order = sorted(s.log, key=lambda x: x[0] == "queue" or x[1:] == ("fs_work_comp",))      # frame done before / after the frame start step
        return {"ret": ret & 1, "log": order, "vic": e.read(vic, 0x500), "vregs": e.read(rg, 512), "err": e.read(e.addr("t41_vic_err") if s.ours else s.bss(72), 52),
                "kt": [e.read(e.symaddr.get(n) or OBJ + 0x3000, 1)[0] for n in kt]}
    cases.update(procinit=procinit, dpc=dpc, clm=clm, isr=isr, bypass=bypass)
    for name in (o.only.split(",") if o.only else list(cases)):
        r = random.Random(o.seed); fails = 0; n = o.n if name in ("procinit", "isr", "bypass") else len(banks) + (o.n if name in RND else 0); msgs = {}
        def one(s, i):
            try: return cases[name](r, i, s, *inp[i])
            except RuntimeError as ex: return {"stop": str(ex)}
        def check(i, v, w):
            v = {k: (dict(x) if isinstance(x, dict) else list(x) if isinstance(x, list) else x) for k, x in v.items()}
            intended(name, inp[i][0], v, w)
            return diff(v, w) if v.keys() == w.keys() else ["%s | %s" % tuple(x.get("stop", "ran") for x in (v, w))]
        inp = [(par(r, i), sizes[i % len(sizes)], r.randrange(8)) for i in range(n)]; ref = []
        for i in range(n):
            ref.append(one(V, i)); d = check(i, ref[i], one(O, i)) + ([ref[i]["stop"]] if "stop" in ref[i] else [])
            if d:
                fails += 1; who = banks[i][0] if i < len(banks) else i
                for m in d[:8]: msgs.setdefault(m.split(" stock ")[0], [0, "%s [%s]" % (m, who)]); msgs[m.split(" stock ")[0]][0] += 1
        if name == "isr": print("isr without a source (ours 0, stock 1): %d" % NOSRC[0])
        print("%s: %d cases %d mismatches" % (name, n, fails)); bad += fails
        for k, (c, m) in list(msgs.items())[:o.show]: print("   %dx %s" % (c, m))
        if o.mutants and not fails:
            fn = {"procinit": "tisp_wdr_process_init", "dpc": "tisp_dpc_gain_interp", "clm": "tisp_clm_pm_resume", "isr": "isp_vic_interrupt_service_routine",
                  "bypass": "tisp_bypass_update"}.get(name, "tisp_%s_init" % name)
            at = sites(O.e, fn); at = random.Random(o.seed).sample(at, min(len(at), o.mutants)); alive = []
            for a in at:
                w = bytes(O.e.uc.mem_read(a, 4)); O.e.uc.mem_write(a, bytes(4)); O.e.uc.ctl_remove_cache(a, a + 4)
                if not any(check(i, ref[i], one(O, i)) for i in range(min(n, 150 if name == "isr" else 12))): alive.append("+%#x" % (a - O.e.symaddr[fn]))
                O.e.uc.mem_write(a, w); O.e.uc.ctl_remove_cache(a, a + 4)
            print("%s: mutants %d of %d killed, alive: %s" % (name, len(at) - len(alive), len(at), " ".join(alive) or "-"))
    return 1 if bad else 0


if __name__ == "__main__": sys.exit(main())
