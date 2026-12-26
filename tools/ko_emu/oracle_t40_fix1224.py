#!/usr/bin/env python3
"""oracle_t40_fix1224.py VENDOR_T40_KO OUR_T40_NOINL_O [--n 400] [--seed 1224] [--only KEY[,KEY]] [--mutants K] [--list]

Proofs for the T40 fixes of openimp #1914 - #1917 and the re-validation rows of #1905, on the hand-oracle harness of
oracle_t40_ho1224.py (same options, same comparison: stop reason, return value, ordered callee log with rendered log
lines, all objects; module pointers by symbol name; --mutants K single-instruction mutants of OUR function must die).
  free   __vb2_queue_free (#1914)          css   csi_video_s_stream (#1915, line 464 of #1917)
  rel    frame_channel_release (#1914: queue base and -EINVAL of the caller)
  tun    isp_core_tuning_init (#1917)      probe tx_isp_csi_probe (#1849, #1917)
  mask   Tzn_Msca_Shd_mask (#1852, #1916)  line  Tzn_Msca_Shd_line_chx (#1916)
  gsminit / gsmmain / gsmsec  tisp_gsm_main_init, tisp_gsm_{main,sec}_long_process_api (#1905)
  lum    tisp_wdr_get_lum_s (#1905)
One documented difference is part of the expectation (docs/BEYOND_VENDOR.md, #1916 like #1782): when the shadow DMA
is busy stock prints the error and returns with the state spinlock (state + 0x740) still held; ours releases it.  The
stock log of such a case gets that one unlock (same lock, the flags the lock call returned) appended before the
comparison; nothing else is relaxed.
#1905 notes: the automatic oracle compares the callback tisp_gsm_main_init registers as a number (here: by symbol)
and logs the o32 padding register a1 of fix_point_mult2 / fix_point_div (int, s64, s64: a1 is not an argument; here
the real arguments a0, a2:a3 and the stack pair are logged and both helpers answer with a planned 64-bit value).
tisp_wdr_get_lum_s gets valid buffers (with random numbers as pointers both sides fault, at different first reads).
Nothing of the vendor module is stored here.
"""
import os, random, signal, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import oracle_t40_ho1224 as H
from ko_emu import STACK_TOP
from unicorn.mips_const import UC_MIPS_REG_SP

u32 = H.u32; M = H.M
BUSY = "[Tzn Msca Err] : SHD dma is busy, write reg value is err\n"

_run = H.Side.run
def run(self, f, c):
    stop, v0, log, mem = _run(self, f, c)
    if f.get("bv_busy_unlock") and not self.ours and stop is None and len(log) == 3 and log[0][0] == "_raw_spin_lock_irqsave" \
            and log[2][0] == "isp_printf" and log[2][-1] == BUSY:
        flags = random.Random("%d/%s/%d" % (c["seed"], "_raw_spin_lock_irqsave", 0)).choice(H.RV["_raw_spin_lock_irqsave"])
        log = log + (("_raw_spin_unlock_irqrestore", log[0][1], flags),)
    return (stop, v0, log, mem)
H.Side.run = run


def h_fix(name):
    def h(self, _):
        a0, _pad, a2, a3 = self.a(4); s0, s1 = struct.unpack("<2I", self.e.read(self.g(UC_MIPS_REG_SP) + 16, 8))
        k = self.nth(name); self.log.append((name, a0, a2, a3, s0, s1))
        r = random.Random("%d/%s/%d" % (self.c["seed"], name, k))
        return (r.choice([0, 1, 0xffff, r.randrange(1 << 16), r.randrange(1 << 32)]), r.choice([0, 0, r.randrange(1 << 32)]))
    return h
H.Side.h_fix_point_mult2 = h_fix("fix_point_mult2"); H.Side.h_fix_point_div = h_fix("fix_point_div")
H.NARGS.update({"__frame_channel_vb2_streamoff": 2, "__vb2_queue_free": 2, "system_irq_func_set": 2, "tisp_event_set_cb": 3, "private_spin_lock_init": 1})


def g_line(r):
    """channel state: 16 draw units of 24 bytes from +100 (type, +4 enable, +6 x0, +8 y0, +10 x1, +12 y1, +16 colour ...);
    mostly real unit types and near coordinates, so every stock branch of the line quantiser runs"""
    st = bytearray(r.randbytes(0x1000)); chn = r.choice([0, 0, 1, 2])
    if r.random() < 0.85:
        for i in range(16):
            u = chn * 0x268 + 100 + 24 * i
            st[u] = r.choice([0, 0, 0, 0, 1, 2, 3, r.randrange(256)]); st[u + 4] = r.choice([0, 1, 1, r.randrange(256)])
            x0 = r.choice([0, 5, 100, r.randrange(4096), r.randrange(65536)]); y0 = r.choice([0, 7, 100, r.randrange(4096), r.randrange(65536)])
            x1 = r.choice([x0, x0 + r.randrange(1, 300), x0 - r.randrange(1, 300), r.randrange(65536)]) & 0xffff
            y1 = r.choice([y0, y0 + r.randrange(1, 300), y0 - r.randrange(1, 300), r.randrange(65536)]) & 0xffff
            struct.pack_into("<4H", st, u + 6, x0, y0, x1, y1)
    return {"st": bytes(st), "vin": r.choice([0, 0, 1, r.randrange(16)]), "chn": chn, "zero": r.random() < 0.1}
def b_line(s, c): return (c["vin"], s.new(bytes(0x1000) if c["zero"] else c["st"]), c["chn"])


def g_gsm(r):
    kind = r.choice(["rand", "rand", "small", "zero", "one"])
    if kind == "zero": hist = bytes(0x400)
    elif kind == "one": hist = bytearray(0x400); struct.pack_into("<I", hist, 4 * r.randrange(256), r.randrange(1, 1 << 23)); hist = bytes(hist)
    elif kind == "small": hist = struct.pack("<256I", *[r.randrange(0x400000) * 2 for _ in range(256)])
    else: hist = r.randbytes(0x400)
    e = [r.randrange(256) for _ in range(4)]
    if r.random() < 0.6: e.sort()
    return {"hist": hist, "edges": bytes(e) + r.randbytes(4), "last": r.randbytes(0x41c), "work": r.randbytes(0x41c)}
def b_gsm(which):
    def b(s, c):
        e = s.e; e.write(e.symaddr["tisp_gsm_%s_hist" % which], c["work"])
        e.write(e.symaddr["tisp_gsm_%s_hist_last" % which], c["last"][:0x414] + c["edges"])
        return (s.new(u32(s.new(c["hist"]))),)
    return b


def g_lum(r):
    top = r.choice([1, 0x40, 0x400, 0x4000, 1 << 32])
    return {"h": struct.pack("<160I", *[r.randrange(top) for _ in range(160)]), "thr": struct.pack("<3H", *[r.choice([0, 1, r.randrange(0x800), r.randrange(65536)]) for _ in range(3)]),
            "lum": r.randbytes(8), "w": r.randbytes(4), "lut": r.randbytes(320)}
def b_lum(s, c):
    h = s.new(c["h"]); thr = s.new(c["thr"] + bytes(2)); lum = s.new(c["lum"]); w = s.new(c["w"]); lut = s.new(c["lut"])
    s.e.write(STACK_TOP - 0x1000 + 16, u32(lut)); return (h, thr, lum, w)


def g_rel(r):
    return {"file": r.randbytes(0x100), "chan": r.randbytes(0x400), "state": r.choice([4, 4, 4, 2, 3, r.randrange(1 << 32)]), "bad": r.choice([None] * 10 + [0, 0xfffff001, M])}
def b_rel(s, c):
    f = s.new(c["file"]); ch = s.new(c["chan"]); s.e.write(ch + 740, u32(c["state"]))
    s.e.write(f + 136, u32(ch if c["bad"] is None else c["bad"])); return (0x1234, f)     # file->private_data


MUT_TIMEOUT = int(os.environ.get("MUT_TIMEOUT", "240"))
def mutants(O, fn, k, rnd, differs, equiv, tmo=None):
    """H.mutants with a time limit per mutant: a mutant that sends our function into an endless loop (a flipped loop
    branch) kept its child busy for hours on the test runner.  The child dies by SIGALRM after MUT_TIMEOUT s and
    counts as killed (stock returned, the mutant did not); it is named in the "hung" list."""
    from elftools.elf.relocation import RelocationSection
    e = O.e; sym = [x for x in e.elf.get_section_by_name(".symtab").iter_symbols() if x.name == fn][0]; a0 = e.symaddr[fn]
    rel = set()
    for sec in e.elf.iter_sections():
        if isinstance(sec, RelocationSection) and sec["sh_info"] == sym["st_shndx"]:
            rel |= {r["r_offset"] - sym["st_value"] for r in sec.iter_relocations()}
    ms = [(ad, new) for ad, new in H.sites(e, fn) if ad - a0 not in rel and ad - a0 not in equiv]
    # equivalent by construction, named per function (equiv_words): instructions whose +1 mutant cannot change anything
    words = next((f.get("equiv_words", ()) for f in H.FNS.values() if fn in f["names"]), ())
    ms = [(ad, new) for ad, new in ms if struct.unpack("<I", e.read(ad, 4))[0] not in words]
    rnd.shuffle(ms); ms = ms[:k]; killed = 0; alive = []; hung = []; capped = []
    for ad, new in ms:
        pid = os.fork()
        if pid == 0:
            try:
                signal.signal(signal.SIGALRM, signal.SIG_DFL); signal.alarm(MUT_TIMEOUT)
                e.write(ad, struct.pack("<I", new)); e.uc.ctl_remove_cache(ad, ad + 4); H.RUNAWAY[0] = False
                # 3 = killed only by a runaway (callee log cap / instruction cap): counted with the hung ones (#2207 D7)
                r = (3 if H.RUNAWAY[0] or getattr(O, "capped", False) or e.stop == "max_insns" else 1) if differs() else 0
            except BaseException:
                r = 2
            os._exit(r)
        st = os.waitpid(pid, 0)[1]
        if os.WIFEXITED(st) and os.WEXITSTATUS(st) == 1: killed += 1
        elif os.WIFEXITED(st) and os.WEXITSTATUS(st) == 3: killed += 1; capped.append("+%x" % (ad - a0))
        elif os.WIFSIGNALED(st) and os.WTERMSIG(st) == signal.SIGALRM: killed += 1; hung.append("+%x" % (ad - a0))
        else: alive.append("+%x%s" % (ad - a0, "" if os.WIFEXITED(st) and os.WEXITSTATUS(st) == 0 else "(emulator crash)"))
    if hung: print("oracle_t40_fix1224 %s: %d mutant(s) never returned within %d s (killed): %s" % (fn, len(hung), MUT_TIMEOUT, " ".join(hung)))
    return killed, len(ms), alive, hung, capped   # same 5-tuple as H.mutants (hung = time limit, capped = runaway cap)
H.mutants = mutants

for k in ("free", "tun", "css", "mask", "probe"): H.FNS[k].pop("issue", None)
H.FNS["mask"]["bv_busy_unlock"] = 1
H.FNS.update({
    # equiv_words: li a2,2 is the memcpy length of the unaligned u16 field reads (t40_dr_u16 copies into a 4-byte stack
    # slot and loads 2 bytes from it); a third byte lands in the slot's unused half, so that mutant is the same
    # function (found: +17c survived)
    "line": dict(names=("Tzn_Msca_Shd_line_chx",), gen=g_line, build=b_line, traps=("system_reg_read", "system_reg_write"), bv_busy_unlock=1,
                 equiv_words=(0x24060002,)),
    "gsminit": dict(names=("tisp_gsm_main_init",), gen=lambda r: {}, build=lambda s, c: (), globals=(("pstMainGsmOri", 4),),
                    traps=("system_irq_func_set", "tisp_event_set_cb", "private_spin_lock_init", "system_reg_write"), div=8),
    "gsmmain": dict(names=("tisp_gsm_main_long_process_api",), gen=g_gsm, build=b_gsm("main"), traps=("fix_point_mult2", "fix_point_div"),
                    globals=(("tisp_gsm_main_hist", 0x41c), ("tisp_gsm_main_hist_last", 0x41c))),
    "gsmsec": dict(names=("tisp_gsm_sec_long_process_api",), gen=g_gsm, build=b_gsm("sec"), traps=("fix_point_mult2", "fix_point_div"),
                   globals=(("tisp_gsm_sec_hist", 0x41c), ("tisp_gsm_sec_hist_last", 0x41c))),
    "lum": dict(names=("tisp_wdr_get_lum_s",), gen=g_lum, build=b_lum),
    "rel": dict(names=("frame_channel_release",), gen=g_rel, build=b_rel, traps=("__frame_channel_vb2_streamoff", "__vb2_queue_free")),
})
MINE = "free,rel,tun,css,mask,probe,line,gsminit,gsmmain,gsmsec,lum"

if __name__ == "__main__":
    if "--only" not in sys.argv and "--list" not in sys.argv: sys.argv += ["--only", MINE]
    sys.modules["__main__"].__doc__ = __doc__
    H.main()
