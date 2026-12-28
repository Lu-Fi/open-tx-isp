#!/usr/bin/env python3
"""oracle_t41_vic_cmd_set_539aa.py VENDOR_T41_KO OUR_T41_O [--n 800] [--seed 41] [--show K] [--mutate K]

The vendor isp_vic_cmd_set (tx-isp-t41.ko 0x3904, .write of /proc/jz/isp/isp-w02: snapraw / mode / dir / help)
against our t41_isp_vic_cmd_set (tx_isp_t41_recovered.o built with the Kbuild flags plus -fno-inline) in Unicorn
(openimp #539).  Every callee of both sides is trapped and logged with its arguments (printf-style callees with
their format text and one value per conversion, strings by content); simple_strtoull, snprintf and copy_from_user
are done by the harness.
State per case: the file / seq_file / sub-device / VIC device chain (valid, NULL or error pointers), width, height,
sensor format (7 = NV12 or RAW), WDR mode 0/1/2, a free or busy snap buffer, the snapraw mode word (0..2, bad), the
directory, the command text (snapraw with vinum / frame count, mode, dir, help, near misses, short and long
writes) and the answers of kmalloc, copy_from_user, isp_malloc_buffer, tisp_mdns_addr_alloc and
wait_for_completion_timeout (done, 0 = timeout, negative runs up to all 600 tries).
Compared: return value, the ordered callee log, every byte of the data region (file, VIC device, registers,
attribute, buffers), the mode word, the directory, the static command buffer and vic_mdma_bypass_onoff.
Known and intended differences, handled by the harness (each checked on its own):
- error exits: the vendor returns without freeing a kmalloc'ed command buffer (vinum != 0, width > 3840, busy,
  MDNS alloc error, bad mode, mode > 2, dir too long); ours frees it.  Checked: exactly one more kfree of that
  buffer, last in the log.
- openimp #1308 (beyond vendor, approved): after a wait that returned 0 or after all 600 negative waits ours
  stops the VIC MDMA (registers +0x300 / +0x308 = 0, msleep(100)) before a buffer is given back, and clears
  vic_mdma_bypass_onoff on the 600-tries exit.  Checked: exactly then, once, before any free.
- file save: ours syncs the cache before filp_open, the vendor between set_fs and vfs_write (same arguments);
  the vendor log is reordered.  get_fs / set_fs: the vendor calls its wrappers, ours uses the kernel macros;
  checked: KERNEL_DS (0) while writing, the old limit restored.
- not generated: a NULL sensor attribute (vendor dereferences it, ours prints and returns -ENODEV), "dir" writes
  shorter than 5 bytes (vendor memcpy of count - 5), filp_open errors (vendor writes through the error pointer).
Coverage: every vendor instruction of the function must have run.
--mutate K (1..8): OUR side gets one changed input the function must honour; every mutant must show mismatches.
"""
import argparse, os, random, re, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu, BASE, STACK_TOP, STACK_SZ
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_V0, UC_MIPS_REG_V1,
                                UC_MIPS_REG_PC, UC_MIPS_REG_RA, UC_MIPS_REG_SP)

VFN, OFN = "isp_vic_cmd_set", "t41_isp_vic_cmd_set"; KVA = 0x81000000; KSZ = 0x4000; GPVA = 0x83000000; M = 0xffffffff
FILE, SEQ, SD, VIC, ATTR, REGS, UBUF, CMDH, SNAP, FILP = 0, 0x200, 0x400, 0x800, 0x1000, 0x1800, 0x2000, 0x2800, 0x3000, 0x3800
CALLS = ("seq_printf", "kmalloc", "copy_from_user", "kfree", "simple_strtoull", "isp_printf", "dma_sync_single_for_device", "virt_to_phys",
         "isp_malloc_buffer", "isp_free_buffer", "phys_to_virt", "tisp_mdns_addr_alloc", "tisp_mdns_addr_free", "vic_mdma_enable", "snprintf",
         "wait_for_completion_timeout", "filp_open", "get_fs", "set_fs", "dma_cache_sync", "vfs_write", "filp_close", "msleep")
CONV = re.compile(r"%(?:%|([-+ #0]*\d*(?:\.\d+)?)(?:ll|l|h|z)?([a-zA-Z]))")
s32 = lambda x: x - (1 << 32) if x & 0x80000000 else x


class Side:
    def __init__(self, path, vendor):
        self.e = e = KoEmu(path, max_insns=2_000_000); e._regions = lambda: []; self.vendor = vendor; self.fn = VFN if vendor else OFN
        e.uc.mem_map(KVA & 0x1fffffff, KSZ); e.uc.mem_map(GPVA & 0x1fffffff, 0x1000); e.gp = GPVA
        names = set(e.symaddr) | set(e.stubs)
        for n in names:
            b = n[8:] if n.startswith("private_") else n
            if b not in CALLS: continue
            if n in e.symaddr: e.uc.hook_add(UC_HOOK_CODE, (lambda c: lambda uc, ad, sz, ud: self.ret(self.trap(c)))(b), None, e.symaddr[n], e.symaddr[n])
            e.hle[n] = (lambda c: lambda e_: self.trap(c))(b)
        if vendor:
            sec = {v: e.secbase[k] for k, v in e.secname.items()}
            self.mode, self.dir, self.cmd = sec[".data"] + 4008, sec[".data"] + 4012, sec[".bss"] + 36
        else:
            self.mode, self.dir, self.cmd = e.symaddr["t41_snapraw_mode"], e.symaddr["t41_vic_dir_buf"], e.symaddr["t41_vic_cmd_buf"]
        self.byp = e.symaddr["vic_mdma_bypass_onoff"]; self.va = e.symaddr[self.fn]
        self.size = [s["st_size"] for s in e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == self.fn][0]
        self.seen = set(); e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: self.seen.add(ad), None, self.va, self.va + self.size - 1)
    def ret(self, v):
        e = self.e; v = v if isinstance(v, tuple) else ((v or 0), 0)
        e.set_reg(UC_MIPS_REG_V0, v[0] & M); e.set_reg(UC_MIPS_REG_V1, v[1] & M); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    def arg(self, k):
        e = self.e
        if k < 4: return e.get_reg((UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)[k])
        return struct.unpack("<I", e.read(e.get_reg(UC_MIPS_REG_SP) + 4 * k, 4))[0]
    def cstr(self, p):
        b = self.e.read(p, 256); return b.split(b"\0")[0]
    def canon(self, p):
        if self.cmd <= p < self.cmd + 64: return ("CMD", p - self.cmd)
        if self.dir <= p < self.dir + 64: return ("DIR", p - self.dir)
        if BASE <= p < self.e.end: return ("MOD", self.cstr(p))
        if STACK_TOP - STACK_SZ <= p < STACK_TOP: return "STK"
        return p
    def fmt(self, k):
        """(format text, canonical values, python values) of a printf-style call whose format is argument k"""
        f = self.cstr(self.arg(k)); vals = []; py = []; k += 1
        for m in CONV.finditer(f.decode("latin1")):
            if m.group(2) is None: continue
            v = self.arg(k); k += 1
            if m.group(2) == "s": s = self.cstr(v); vals.append(s); py.append(s.decode("latin1"))
            else: vals.append(v); py.append(s32(v) if m.group(2) in "di" else v)
        return f, tuple(vals), py
    def trap(self, name):
        e = self.e; a = [self.arg(k) for k in range(4)]; c = self.c; L = self.log.append
        if name == "seq_printf": f, v, _ = self.fmt(1); L((name, a[0], f, v)); return 0
        if name == "isp_printf": f, v, _ = self.fmt(1); L((name, a[0], f, v)); return 0
        if name == "snprintf":
            f, v, py = self.fmt(2); it = iter(py)
            out = CONV.sub(lambda m: "%" if m.group(2) is None else ("%" + m.group(1) + m.group(2)) % next(it), f.decode("latin1")).encode("latin1")[:a[1] - 1]
            e.write(a[0], out + b"\0"); L((name, self.canon(a[0]), a[1], f, v)); return len(out)
        if name == "kmalloc": L((name, a[0], a[1])); self.nk += 1; return c["km"][self.nk - 1]
        if name == "copy_from_user":
            L((name, self.canon(a[0]), a[1], a[2]))
            if c["cfu"]: return c["cfu"]
            e.write(a[0], e.read(a[1], a[2])); return 0
        if name == "simple_strtoull":
            p = a[0]; t = e.read(p, 80); base = a[2]; i = 0
            if base == 0:
                base = 10
                if t[:1] == b"0": base = 8; i = 1
                if t[:2].lower() == b"0x" and chr(t[2]) in "0123456789abcdefABCDEF": base = 16; i = 2
            v = 0
            while i < len(t) and chr(t[i]).lower() in "0123456789abcdef"[:base]: v = v * base + int(chr(t[i]), 16); i += 1
            if a[1]: e.write(a[1], struct.pack("<I", p + i))
            L((name, self.canon(a[0]), self.canon(a[1]), a[2])); v &= (1 << 64) - 1; return (v & M, v >> 32)
        if name == "virt_to_phys": L((name, a[0])); return a[0] & 0x1fffffff
        if name == "phys_to_virt": L((name, a[0])); return (a[0] | 0x80000000) if a[0] else 0
        if name == "isp_malloc_buffer": L((name, a[0])); return c["imb"]
        if name == "tisp_mdns_addr_alloc":
            L((name, a[0], a[1], a[2]))
            if c["mdr"]: return c["mdr"]
            e.write(a[1], struct.pack("<I", c["mdv"])); e.write(a[2], struct.pack("<I", c["mdp"])); return 0
        if name == "vic_mdma_enable": L((name,) + tuple(self.arg(k) for k in range(7))); return 0
        if name == "wait_for_completion_timeout":
            L((name, a[0], a[1])); w = c["waits"][min(self.nw, len(c["waits"]) - 1)]; self.nw += 1; self.wres.append(w); return w
        if name == "filp_open": L((name, self.cstr(a[0]), a[1], a[2])); return KVA + FILP
        if name == "get_fs": e.write(a[0], struct.pack("<I", c["fs"])); return 0
        if name == "set_fs": self.fs.append(a[0]); return 0
        if name == "vfs_write": self.fsw.append(struct.unpack("<I", e.read(GPVA + 24, 4))[0]); L((name, a[0], a[1], a[2], (a[3] - a[0]) & M)); return a[2]
        if name == "msleep": self.own.append((len(self.log), a[0])); return 0
        if name in ("kfree", "isp_free_buffer", "tisp_mdns_addr_free"): L((name, a[0])); return 0
        L((name,) + tuple(a)); return 0                                  # dma_sync_single_for_device, dma_cache_sync, filp_close
    def run(self, c):
        e = self.e; self.c = c; self.log = []; self.own = []; self.fs = []; self.fsw = []; self.wres = []; self.nk = self.nw = 0
        e.write(KVA, c["mem"]); e.write(self.mode, struct.pack("<I", c["mode"])); e.write(self.dir, c["dir"]); e.write(self.cmd, c["stale"][:33])
        e.write(self.byp, struct.pack("<I", c["byp"])); e.write(GPVA + 24, struct.pack("<I", c["fs"]))
        r = e.call(self.fn, KVA + FILE, KVA + UBUF, c["count"], 0)
        st = e.read(self.mode, 4) + e.read(self.dir, 64) + e.read(self.cmd, 33)
        return {"stop": r.stop, "ret": e.get_reg(UC_MIPS_REG_V0), "log": list(self.log), "mem": e.read(KVA, KSZ), "st": st,
                "byp": struct.unpack("<I", e.read(self.byp, 4))[0], "own": list(self.own), "fs": list(self.fs), "fsw": list(self.fsw),
                "fs_end": struct.unpack("<I", e.read(GPVA + 24, 4))[0], "wres": list(self.wres)}


def junk(rnd, n):
    """random bytes without digits / hex letters / NUL (stale buffer contents must not parse as numbers)"""
    ok = [b for b in range(1, 256) if chr(b) not in "0123456789abcdefABCDEFxX"]; return bytes(rnd.choice(ok) for _ in range(n))


def gen(rnd):
    ch = rnd.choice; mem = bytearray(rnd.randbytes(KSZ)); w = lambda off, v: mem.__setitem__(slice(off, off + 4), struct.pack("<I", v & M))
    chain = ch(["ok"] * 30 + ["sd0", "sderr", "vic0", "vicerr"])
    w(FILE + 136, KVA + SEQ); w(SEQ + 76, {"sd0": 0, "sderr": ch([0xfffff001, 0xfffffff4])}.get(chain, KVA + SD))
    w(SD + 268, {"vic0": 0, "vicerr": ch([0xfffff001, 0xffffffea])}.get(chain, KVA + VIC))
    w(VIC + 276, ch([640, 1280, 1920, 2560, 3840, 3840, 3841, 4096, rnd.randrange(1, 5000)])); w(VIC + 280, ch([360, 720, 1080, 1440, rnd.randrange(1, 3000)]))
    w(VIC + 328, KVA + ATTR); w(VIC + 232, KVA + REGS); w(VIC + 424, ch([0] * 7 + [0x04800000])); w(VIC + 428, ch([KVA + SNAP, 0x84800000]))
    w(ATTR + 128, ch([7, 7, 0, 1, 8, rnd.randrange(0, 20)])); w(ATTR + 148, ch([0, 0, 1, 2, 2]))
    kind = ch(["snap"] * 12 + ["mode"] * 3 + ["dir"] * 3 + ["help"] * 2 + ["miss"] * 3)
    if kind == "snap": t = ch(["snapraw 0 %d\n" % ch([0, 1, 2, 3, 4]), "snapraw 0 2\n", "snapraw 0\n", "snapraw\n", "snapraw %d 2\n" % ch([1, 2, 0x10]), "snapraw 0x0 03\n", "snapraw 00 1\n"])
    elif kind == "mode": t = "mode %s\n" % ch(["0", "1", "2", "2", "3", "7", "0x1", "x"])
    elif kind == "dir": t = "dir %s\n" % ch(["/tmp", "/mnt/sd", "", "/a", "/" + "p" * ch([20, 57, 61, 62, 63, 64, 80])])
    elif kind == "help": t = ch(["help\n", "help", "helpme\n"])
    else: t = ch(["snapra 0 1\n", "snaprax 0 1\n", "mod 1\n", "mode", "di /tmp\n", "hel\n", "x\n", "\n", "SNAPRAW 0 1\n", "sna\0raw 0 1\n", "help"[:ch([1, 2, 3])]])
    t = t.encode()
    if ch([0, 0, 0, 1]) and kind != "dir": t = t + b" " * ch([20, 22, 30, 40, 60, 70])       # long writes: kmalloc'ed command buffer
    if kind == "dir" and len(t) < 5: t = b"dir /\n"
    stale = junk(rnd, 0x400); mem[UBUF:UBUF + 0x400] = junk(rnd, 0x400); mem[UBUF:UBUF + len(t)] = t; mem[CMDH:CMDH + 0x400] = stale
    wk = ch(["done"] * 6 + ["tmo", "tmo", "neg", "neg", "negall", "mix"])
    waits = {"done": [ch([1, 20])], "tmo": [0], "neg": [-512 & M] * rnd.randrange(1, 5) + [ch([1, 0])], "negall": [-512 & M], "mix": [ch([0, 5]), ch([-1 & M, 0, 3]), 1]}[wk]
    return {"mem": bytes(mem), "count": len(t), "mode": ch([0, 0, 1, 1, 2, 2, 2, 3, 9]), "dir": ch([b"/tmp", b"/mnt/x", junk(rnd, 12)]).ljust(64, b"\0"),
            "stale": stale, "byp": rnd.randrange(1, 1 << 32), "fs": ch([0x80000000, 0x7fff8000]), "km": [ch([KVA + CMDH] * 9 + [0]) if len(t) >= 33 else None, ch([KVA + SNAP] * 5 + [0])],
            "cfu": ch([0] * 12 + [len(t)]), "imb": ch([0x04800000] * 4 + [0]), "mdr": ch([0] * 6 + [-12 & M, -1 & M]), "mdv": 0x84a00000, "mdp": ch([0x04a00000] * 5 + [0]),
            "waits": waits, "kind": kind, "text": t}


def mutated(c, k, rnd):
    """the case with one input changed for our side; None when the case does not reach it"""
    c = dict(c); m = bytearray(c["mem"]); rd = lambda off: struct.unpack("<I", m[off:off + 4])[0]; w = lambda off, v: m.__setitem__(slice(off, off + 4), struct.pack("<I", v & M))
    snap = c["kind"] == "snap" and c["text"].startswith(b"snapraw 0 ") and rd(SEQ + 76) == KVA + SD and rd(SD + 268) == KVA + VIC and not c["cfu"] and c["km"][0] != 0
    free = snap and rd(VIC + 424) == 0 and rd(VIC + 276) <= 3840
    if k == 1 and free and c["mode"] < 3: w(ATTR + 148, 0 if rd(ATTR + 148) else 2)            # WDR mode
    elif k == 2 and free and c["mode"] < 3: w(ATTR + 128, 0 if rd(ATTR + 128) == 7 else 7)      # sensor format
    elif k == 3 and free: c["mode"] = (c["mode"] + 1) % 3                                       # snapraw mode word
    elif k == 4 and snap: w(VIC + 276, rd(VIC + 276) ^ 0x10)                                    # width
    elif k == 5 and snap: w(VIC + 280, rd(VIC + 280) + 1)                                       # height
    elif k == 6 and snap and rd(VIC + 276) <= 3840: w(VIC + 424, 0 if rd(VIC + 424) else 0x04800000)   # snap buffer busy / free
    elif k == 7 and c["kind"] in ("mode", "dir", "help") and rd(SEQ + 76) == KVA + SD and rd(SD + 268) == KVA + VIC and not c["cfu"] and c["km"][0] != 0:
        m[UBUF] ^= 0x20                                                                         # first letter of the command
    elif k == 8 and free and c["mode"] < 3 and c["waits"][0] < 0x80000000: c["waits"] = [-512 & M] * 3 + c["waits"]   # three interrupted waits first
    else: return None
    c["mem"] = bytes(m); return c


def expect(c, v):
    """the log and own-code facts ours must show, from the vendor result"""
    log = list(v["log"]); i = 0
    while i < len(log):                                                  # cache sync before filp_open (ours), same arguments
        if log[i][0] == "dma_cache_sync" and i and log[i - 1][0] == "filp_open": log[i - 1], log[i] = log[i], log[i - 1]
        i += 1
    cmdbuf = c["km"][0]
    # snapraw mode 0, frame allocation failed (openimp #2160): the vendor converts NULL (a wild 0x80000000 on the chip,
    # 0 in this harness) and arms the MDMA with it; ours takes 0 = no buffer without the conversion
    log[:] = [x for x in log if x != ("virt_to_phys", 0)]
    if cmdbuf and ("kfree", cmdbuf) not in log and ("kmalloc", c["count"] + 1, 0x24000c0) in log[:1]: log.append(("kfree", cmdbuf))
    # openimp #2160: the second argument of "snapraw N" starts at the end of the text when nothing follows (the vendor reads on)
    pos = [n for n, x in enumerate(log) if x[0] == "simple_strtoull"]
    if len(pos) > 1 and c["count"] < 33 and log[pos[1]][1] > ("CMD", c["count"]): log[pos[1]] = ("simple_strtoull", ("CMD", c["count"])) + log[pos[1]][2:]
    exhausted = sum(1 for x in v["wres"] if x & 0x80000000) >= 600 and bool(v["wres"][-1] & 0x80000000)   # the 600 tries are shared by both WDR passes
    armed = exhausted or any(x == 0 for x in v["wres"])
    return log, armed, exhausted


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=800); ap.add_argument("--seed", type=int, default=41); ap.add_argument("--show", type=int, default=4)
    ap.add_argument("--mutate", type=int, default=0)
    a = ap.parse_args(); rnd = random.Random(a.seed); V = Side(a.vendor, True); O = Side(a.ours, False); bad = 0; kinds = {}; ran = 0; stats = {"leakfix": 0, "armed": 0, "frames": 0}
    def k(name): kinds[name] = kinds.get(name, 0) + 1
    for n in range(a.n):
        c = gen(rnd); co = c
        if a.mutate:
            co = mutated(c, a.mutate, rnd)
            if co is None: continue
        v, o = V.run(c), O.run(co); ran += 1
        # openimp #2160 (beyond vendor): the command text ends at count, the vendor keeps what lies behind it
        if not c["cfu"] and any(x[0] == "copy_from_user" for x in v["log"]):
            if c["count"] < 33: v["st"] = v["st"][:68 + c["count"]] + bytes(33 - c["count"])
            elif c["km"][0]: v["mem"] = v["mem"][:CMDH + c["count"]] + b"\0" + v["mem"][CMDH + c["count"] + 1:]
        if v["stop"] is not None: sys.exit("oracle: the vendor function stopped in case %d (%r): %s" % (n, c["text"][:20], v["stop"]))
        log, armed, exhausted = expect(c, v); d = []
        stats["leakfix"] += len(log) > len(v["log"]); stats["armed"] += armed; stats["frames"] += sum(1 for x in log if x[0] == "vfs_write")
        if o["stop"] is not None: d.append("ours stopped: %s" % o["stop"]); k("stop")
        if v["ret"] != o["ret"]: d.append("return vendor %#x ours %#x" % (v["ret"], o["ret"])); k("ret")
        if log != o["log"]:
            i = next((i for i, (x, y) in enumerate(zip(log, o["log"])) if x != y), min(len(log), len(o["log"]))); k("calls")
            d.append("call %d: expected %s ours %s" % (i, log[i] if i < len(log) else "-", o["log"][i] if i < len(o["log"]) else "-"))
        if a.mutate:
            om = bytearray(o["mem"])
            for i in range(KSZ):                                       # a changed input byte ours left alone counts as equal
                if c["mem"][i] != co["mem"][i] and om[i] == co["mem"][i]: om[i] = v["mem"][i]
            if bytes(om) != v["mem"]: d.append("memory differs"); k("mem")
            bad += bool(d); continue
        om = bytearray(o["mem"]); r3 = slice(REGS + 0x300, REGS + 0x304); r8 = slice(REGS + 0x308, REGS + 0x30c)
        if armed:
            if om[r3] != bytes(4) or om[r8] != bytes(4): d.append("#1308: MDMA not stopped"); k("disarm")
            om[r3] = v["mem"][r3]; om[r8] = v["mem"][r8]
        if bytes(om) != v["mem"]:
            offs = sorted({i & ~3 for i in range(KSZ) if om[i] != v["mem"][i]}); k("mem"); d.append("%d words differ, first +%#x" % (len(offs), offs[0]))
        if v["st"] != o["st"]: d.append("mode / dir / command buffer differ: %s %s" % (v["st"][64:].hex(), o["st"][64:].hex())); k("static")
        if o["byp"] != (0 if exhausted else v["byp"]): d.append("bypass flag vendor %#x ours %#x" % (v["byp"], o["byp"])); k("bypass")
        if len(o["own"]) != armed or any(x[1] != 100 for x in o["own"]): d.append("#1308: msleep calls %d, expected %d" % (len(o["own"]), armed)); k("disarm")
        elif armed and any(x[0] not in ("tisp_mdns_addr_free", "kfree", "isp_free_buffer") for x in o["log"][o["own"][0][0]:]): d.append("#1308: stop not last before the frees"); k("disarm")
        nf = sum(1 for x in log if x[0] == "vfs_write")
        if v["fs"] != [0, c["fs"]] * nf or o["fsw"] != [0] * nf or o["fs_end"] != c["fs"]: d.append("address limit handling"); k("fs")
        if d:
            bad += 1
            if bad <= a.show: print("case %d %r count %d mode %d: %s" % (n, c["text"][:24], c["count"], c["mode"], "; ".join(d)[:700]))
    if a.mutate:
        print("oracle_t41_vic_cmd_set_539aa: mutant %d: %d of %d cases differ (%s)" % (a.mutate, bad, ran, "dies" if bad else "SURVIVES")); sys.exit(0 if bad else 1)
    left = sorted(x - V.va for x in set(range(V.va, V.va + V.size, 4)) - V.seen)
    print("oracle_t41_vic_cmd_set_539aa: %d cases (%d frames saved, %d with the #1308 stop, %d with the freed command buffer), %d mismatches (%s); vendor insns run %d/%d; never run: %s"
          % (a.n, stats["frames"], stats["armed"], stats["leakfix"], bad, " ".join("%s:%d" % kv for kv in sorted(kinds.items())) or "-", len(V.seen), V.size // 4,
             " ".join("+%x" % x for x in left[:24]) or "-"))
    sys.exit(1 if bad or left else 0)


if __name__ == "__main__":
    main()
