#!/usr/bin/env python3
"""oracle_t40_core_isr_self.py OLD_T40_O NEW_T40_O [--n 1000] [--seed 40] [--all]

Self-oracle of the T40 ispcore_interrupt_service_routine: the same function of two builds of
tx_isp_t40_recovered.c (both with tests/t40_recovered_o.sh --noinline, so every callee is a real call) run in
Unicorn on the same random state.  The function is a mix of stock flow and code of our own (frame hand-over, bounded
FIFO wait, counters), so there is no stock reference for it as a whole; this proves that a rewrite keeps what the old
object does.

Per case: the three status words and the wake word of the register window, the frame schedule table (six 216-byte
entries: pending / partner / users / FIFO index / link / pad), the frame-use bytes, the vblank-measure bytes, the
handler table irq_func_cb (some of the 74 used slots get a handler), the option words (output-1 direct pop, tail
poll, spin budget, diagnostics) and how many reads the two FIFO-ready words need before bit 0 comes up.  Every
callee is answered here and logged with its arguments; Tzn_Msca_addr_fifo_read returns a scripted address pair
(sometimes above 0xc0000000, sometimes nothing).

Compared: return value (v0, v1), the ordered callee log, the ordered register writes, the schedule table and core
state bytes and every named object of the module's writable sections that the call changed (name and new bytes).

Without --all the cases stay inside the domain where the rewrite is meant to be equal.  Outside it the old lift
differs from stock and the rewrite follows stock (openimp #1724): a negative isp_ch0_pre_dequeue_time (stock tests
> 0 signed), a shared-frame link word >= 0x80000000 (stock divides signed), and the return value when the spin
budget ends a FIFO wait (old: a left-over register, new: 1).  --all adds those cases; they must then differ.
Not compared: regtrace_irq_func_cb_stride_mismatch_count.  The old loop counted every call of the second handler bank
as a stride mismatch (it compared the slot with a scaled pointer, index + 168 instead of index + 42); the rewrite
walks the table by index, the counter stays 0.  Nor the four regtrace_irq_func_cb_last_frame_* summary words: the old
loop published them after slot 28 (its end test added 1 to a pointer, i.e. 4), so the calls of slots 29..31 and
71..73 were missing; the rewrite publishes after the loop (the per-call words they are copied from are compared).
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_MEM_WRITE, UC_HOOK_MEM_READ
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_V0, UC_MIPS_REG_V1, UC_MIPS_REG_SP

M = 0xffffffff; FN = "ispcore_interrupt_service_routine"
WINSZ = 0x41000; SDSZ = 0x200; STSZ = 0x400; TBLSZ = 6 * 216; HSTUB = 0x6f000000; NH = 12
# callees answered here: name -> number of logged argument registers
LOGGED = {"tx_ls_isr": 0, "system_reg_read": 1, "update_isp_osd": 0, "private_do_gettimeofday": 0, "tisp_push_frame_count": 1,
          "private_schedule_work": 0, "ispcore_irqstatus_func": 1, "ispcore_irqstatusSec_func": 1, "regtrace_fr_mark": 2}
QUIET = {"printk": 0, "t40_printk": 0, "___ratelimit": 1, "__ratelimit": 1, "regtrace_isr_diag_sample": 0, "regtrace_isr_diag_dump": 0,
         "regtrace_fr2_ev": 0, "regtrace_is_kernel_ptr": 1, "sched_clock": 0}
SKIPOBJ = {"regtrace_irq_func_cb_stride_mismatch_count", "regtrace_irq_func_cb_last_frame_calls", "regtrace_irq_func_cb_last_frame_slots0",
           "regtrace_irq_func_cb_last_frame_slots1", "regtrace_irq_func_cb_last_frame_slots2"}
OPTS = ["regtrace_t40_isr_ch1_direct", "regtrace_isr_tail_poll", "regtrace_isr_spin_budget", "regtrace_fr_big",
        "regtrace_isr_oem_state_load", "regtrace_enable_isp_3a_diag", "regtrace_isr_drain_diag", "regtrace_core_isr_oem_frame_event"]


class Side:
    def __init__(self, path):
        self.e = e = KoEmu(path, max_insns=3_000_000); self.log = []; self.wr = []; self.win = None; self.c = None
        if FN not in e.symaddr: sys.exit("%s: no symbol %s" % (path, FN))
        miss = [n for n in ("regtrace_core_isr_frame_done", "regtrace_fr_mark", "Tzn_Msca_addr_fifo_read") if n not in e.symaddr]
        if miss: sys.exit("%s: %s inlined - build the object with tests/t40_recovered_o.sh --noinline" % (path, ", ".join(miss)))
        def put(name, h):
            e.hle[name] = h
            if name in e.symaddr: e.stubname[e.symaddr[name]] = name
        for name, na in LOGGED.items(): put(name, lambda _, name=name, na=na: self.h_log(name, na))
        for name, rv in QUIET.items(): put(name, lambda _, rv=rv: (rv, self.g(UC_MIPS_REG_V1)))
        put("isp_printf", self.h_print); put("Tzn_Msca_addr_fifo_read", self.h_fifo); put("Tzn_Msca_addr_fifo_write", lambda _: self.h_log("fifo_write", 4))
        put("regtrace_core_isr_frame_done", self.h_done); put("tx_isp_send_event_to_remote", lambda _: self.h_log("send_event", 2))
        e.uc.mem_map(HSTUB, 0x1000)
        for k in range(NH):
            e.stubname[HSTUB + 16 * k] = "handler%d" % k; e.hle["handler%d" % k] = lambda _, k=k: self.h_handler(k)
        # the module's writable sections: start image and the named objects in them
        self.wsec = [(b, e.elf.get_section(i)["sh_size"]) for i, b in e.secbase.items() if e.elf.get_section(i)["sh_flags"] & 1]
        self.image = [e.read(b, n) for b, n in self.wsec]
        self.objs = {}
        for s in e.elf.get_section_by_name(".symtab").iter_symbols():
            if s["st_info"]["type"] == "STT_OBJECT" and s["st_size"] and isinstance(s["st_shndx"], int) and "." not in s.name:
                i = s["st_shndx"]
                if i in e.secbase and e.elf.get_section(i)["sh_flags"] & 1:
                    self.objs.setdefault(s.name, (e.secbase[i] + s["st_value"], s["st_size"]))
    def g(self, r): return self.e.get_reg(r)
    def args(self, n): return tuple(self.g(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)[:n])
    def h_log(self, name, na):
        self.log.append((name,) + self.args(na))
        return (self.c["rv"].get(name, 0) if name != "system_reg_read" else self.c["sysreg"][len(self.log) % 4], self.g(UC_MIPS_REG_V1))
    def h_print(self, _):
        sp = self.g(UC_MIPS_REG_SP)
        raw = (self.g(UC_MIPS_REG_A2), self.g(UC_MIPS_REG_A3)) + struct.unpack("<3I", self.e.read(sp + 16, 12))
        # an argument that points into the module is a string: log its text, the address differs between the builds
        self.log.append(("isp_printf", self.g(UC_MIPS_REG_A0), self.e.read(self.g(UC_MIPS_REG_A1), 12)) +
                        tuple(self.e.read(v, 12) if 0x10000000 <= v < self.e.end else v for v in raw[:self.e.read(self.g(UC_MIPS_REG_A1), 100).split(b"\0")[0].count(b"%")]))
        return (0, self.g(UC_MIPS_REG_V1))
    def h_fifo(self, _):
        a = self.args(4); k = self.nfifo; self.nfifo += 1; self.log.append(("fifo_read", a[0], a[1], a[2] == a[3]))
        pair = self.c["fifo"][k % len(self.c["fifo"])]
        if pair is not None: self.e.write(a[2], struct.pack("<I", pair[0])); self.e.write(a[3], struct.pack("<I", pair[1]))
        return (0, self.g(UC_MIPS_REG_V1))
    def h_done(self, _):
        sp = self.g(UC_MIPS_REG_SP); a = self.args(4); uv, desc = struct.unpack("<2I", self.e.read(sp + 16, 8))
        self.log.append(("frame_done",) + a + (uv, self.e.read(desc, 4)))
        return (self.c["rv"]["done"], self.g(UC_MIPS_REG_V1))
    def h_handler(self, k):
        self.log.append(("handler", k, self.g(UC_MIPS_REG_A0))); return (self.c["hret"][k], self.g(UC_MIPS_REG_V1))
    def on_write(self, uc, access, addr, size, value, ud): self.wr.append((addr - self.win, size, value & M))
    def on_read(self, uc, access, addr, size, value, ud):
        off = addr - self.win
        if off in (0x1617c, 0x1717c):
            i = off == 0x1717c; self.nready[i] += 1
            uc.mem_write(addr, struct.pack("<I", self.c["readyval"][i] | (1 if self.nready[i] > self.c["ready"][i] else 0)))
    def setv(self, name, data):
        if name not in self.objs: return False
        a, n = self.objs[name]; assert len(data) <= n, name; self.e.write(a, data); return True

    def run(self, c):
        e = self.e; e.heap_reset(); self.c = c; self.log = []; self.nfifo = 0; self.nready = [0, 0]
        for (b, n), img in zip(self.wsec, self.image): e.write(b, img)
        win = e.alloc(WINSZ); sd = e.alloc(SDSZ); st = e.alloc(STSZ); tbl = e.alloc(TBLSZ)
        if self.win is None:
            self.win = win; e.uc.hook_add(UC_HOOK_MEM_WRITE, self.on_write, None, win, win + WINSZ - 1)
            e.uc.hook_add(UC_HOOK_MEM_READ, self.on_read, None, win + 0x16000, win + 0x17fff)
        assert win == self.win
        e.write(win, b"\0" * WINSZ); e.write(sd, c["sd"]); e.write(st, c["st"]); e.write(tbl, c["tbl"])
        for off, v in c["reg"].items(): e.write(win + off, struct.pack("<I", v))
        e.write(sd + 232, struct.pack("<I", win)); e.write(sd + 268, struct.pack("<I", st)); e.write(st + 628, struct.pack("<I", tbl))
        have = []
        for name, data in c["glob"].items(): have.append((name, self.setv(name, data)))
        self.setv("ispcore_sd", struct.pack("<I", sd))
        self.setv("irq_func_cb", b"".join(struct.pack("<I", 0 if h is None else HSTUB + 16 * h) for h in c["cb"]))
        self.wr = []; self.before = {n: e.read(a, sz) for n, (a, sz) in self.objs.items()}
        r = e.call(FN, sd)
        v = (self.g(UC_MIPS_REG_V0), self.g(UC_MIPS_REG_V1)) if r.stop is None else None
        heap = (e.read(sd, SDSZ), e.read(st, STSZ), e.read(tbl, TBLSZ))
        # the objects the call changed (against the state right before it; pointers in untouched objects differ by build)
        objs = {n: v for n, v in ((n, e.read(a, sz)) for n, (a, sz) in self.objs.items()) if v != self.before[n] and n not in SKIPOBJ}
        return {"stop": r.stop, "ret": v, "log": tuple(self.log), "wr": tuple(self.wr), "heap": heap, "objs": objs, "have": tuple(have)}


def gen(rnd, wide):
    ch = rnd.choice; rb = rnd.randbytes
    def bits(cands): return sum(b for b in cands if rnd.random() < 0.45)
    s0 = bits([1, 2, 4, 8, 0x10, 0x20, 0x100, 0x200, 0x400, 0x2000, 0x40, 0x800, 0x80000000]); s1 = bits([1, 2, 4, 8, 0x10, 0x20, 0x100, 0x200, 0x400, 0x2000, 0x80, 0x1000])
    reg = {0x40028: s0, 0x40038: s1, 0x40068: ch([0, 0, 0, 0x10, 0x20, 0x30, 0x41, rnd.randrange(1 << 32)]), 0x400a8: ch([0, 0x2000000, 0x2000000, rnd.randrange(1 << 32)]),
           0x40100: rnd.randrange(1 << 32), 0x16750: rnd.randrange(1 << 32), 0x16008: rnd.randrange(1 << 32), 0x17008: rnd.randrange(1 << 32), 0x1675c: rnd.randrange(1 << 32)}
    tbl = bytearray(rb(6 * 216))
    for k in range(6):
        o = 216 * k
        tbl[o + 112:o + 116] = struct.pack("<I", ch([0, 1, 2, 3, 4, 5, 7, 300, 0x7fffffff] + ([0x80000001, 0xfffffffe] if wide else [])))
        tbl[o + 120:o + 124] = struct.pack("<I", ch([0, 1, 2, 3, 9]))
        tbl[o + 208] = ch([0, 0, 1, 2]); tbl[o + 209] = ch([0, 1, 2, 3, 4, 5, 7, 255]); tbl[o + 210] = ch([0, 0, 1, 2, 254, 255])
        tbl[o + 211] = ch([0, 1, 2, 3, 4, 5]); tbl[o + 212] = ch([0, 1, 1, 2, 3])
    budget = ch([20000, 20000, 1, 2, 3, 6, 0]); ready = [ch([0, 0, 1, 2, 3, 5]), ch([0, 0, 1, 2, 4])]
    if wide and rnd.random() < 0.3: ready[rnd.randrange(2)] = 50; budget = ch([1, 2, 3, 6])
    if budget == 0 or not wide: budget = budget if budget > max(ready) + 1 else 20000     # inside the domain the budget never ends a wait
    pdt = ch([0, 0, 1, 5, 0x7fffffff] + ([-1, -5] if wide else []))
    def w(v): return struct.pack("<I", v & M)
    glob = {"frame_use_num": bytes(ch([0, 0, 1, 2, 5]) for _ in range(6)), "frame_use_num_tmp": bytes(ch([0, 0, 1, 2, 5]) for _ in range(6)),
            "frame_vb_measure": bytes([ch([0, 1, 2, 3, 4]), ch([0, 1, 2, 3, 4]), 0, 0]), "isp_ch0_pre_dequeue_time": w(pdt),
            "tmp_addr": w(rnd.randrange(1 << 32)), "tmp_addr_uv": w(rnd.randrange(1 << 32)),
            "regtrace_t40_isr_ch1_direct": bytes([ch([1, 1, 0])]), "regtrace_isr_tail_poll": bytes([ch([0, 0, 0, 1])]),
            "regtrace_isr_spin_budget": w(budget), "regtrace_fr_big": bytes([ch([0, 0, 1])]), "regtrace_isr_oem_state_load": w(ch([0, 0, 1])),
            "regtrace_enable_isp_3a_diag": bytes([ch([0, 0, 1])]), "regtrace_isr_drain_diag": bytes([ch([0, 1])]),
            "regtrace_core_isr_oem_frame_event": bytes([ch([0, 0, 1])]), "regtrace_irq_func_cb_log_count": w(ch([0, 7, 8, 9])),
            "regtrace_3a_isr_count": w(ch([0, 3, 4, 9])), "regtrace_isr_oem_state_load_count": w(ch([0, 3, 4, 9]))}
    for n in ("adr_static_tmp_storage", "defog_static_tmp_storage", "lce_static_tmp_storage", "ae_static_tmp_storage", "ae_hist_tmp_storage",
              "awb_static_tmp_storage", "isp_err", "isp_overflow", "isp_breakfrm"):
        glob[n] = w(rnd.randrange(1 << 32)) * (2 if n.endswith("storage") else 1)
    glob["isp_ch0_frm_done_storage"] = rb(12)
    cb = [ch([None, None] + list(range(NH))) for _ in range(84)]
    def pair(): return ch([None, (0, 0), (rnd.randrange(1, 0xc0000000), rnd.randrange(1 << 32)), (rnd.randrange(0xc0000000, 1 << 32), 7), (0x12345000, 0x12346000)])
    return {"reg": reg, "tbl": bytes(tbl), "sd": rb(SDSZ), "st": rb(STSZ), "glob": glob, "cb": cb, "ready": ready,
            "readyval": [rnd.randrange(1 << 32) & ~1, rnd.randrange(1 << 32) & ~1], "fifo": [pair() for _ in range(7)],
            "hret": [ch([1, 1, 1, 0, 2, 0xffffffea]) for _ in range(NH)], "sysreg": [rnd.randrange(1 << 32), ch([0, 1, 0x300, 0xf01]), 0, 1],
            "rv": {"done": ch([0, 0xffffffc3])}, "wide": (pdt < 0, budget <= max(ready) + 1)}


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("old"); ap.add_argument("new")
    ap.add_argument("--n", type=int, default=1000); ap.add_argument("--seed", type=int, default=40); ap.add_argument("--all", action="store_true")
    a = ap.parse_args(); A = Side(a.old); B = Side(a.new)
    rnd = random.Random(a.seed); bad = 0; stops = 0; kinds = {}; calls = {}
    for n in range(a.n):
        c = gen(rnd, a.all); ra = A.run(c); rb = B.run(c)
        if ra["stop"] is not None: stops += 1
        if n == 0:
            unset = [k for k, ok in ra["have"] if not ok]
            if unset: print("note: not in the old object (folded away): %s" % " ".join(unset))
            if ra["have"] != rb["have"]: sys.exit("oracle: the two objects do not have the same option words")
        for x in ra["log"]: calls[x[0]] = calls.get(x[0], 0) + 1
        d = [k for k in ("stop", "ret", "log", "wr", "heap") if ra[k] != rb[k]]
        d += ["obj:" + k for k in sorted(set(ra["objs"]) | set(rb["objs"])) if ra["objs"].get(k) != rb["objs"].get(k)]
        if d:
            bad += 1
            for k in d: kinds[k] = kinds.get(k, 0) + 1
            if bad <= 4:
                msg = []
                for k in d[:4]:
                    if k in ("log", "wr"):
                        i = next((i for i in range(min(len(ra[k]), len(rb[k]))) if ra[k][i] != rb[k][i]), min(len(ra[k]), len(rb[k])))
                        msg.append("%s first diff at %d of %d/%d: old %s new %s" % (k, i, len(ra[k]), len(rb[k]), str(ra[k][max(0, i - 1):i + 2])[:260], str(rb[k][max(0, i - 1):i + 2])[:260]))
                    elif k.startswith("obj:"): msg.append("%s old %s new %s" % (k, (ra["objs"].get(k[4:]) or b"").hex()[:48] or "unchanged", (rb["objs"].get(k[4:]) or b"").hex()[:48] or "unchanged"))
                    else: msg.append("%s old %s new %s" % (k, str(ra[k])[:80], str(rb[k])[:80]))
                print("case %d (status %#x %#x, wide %s) differs: %s" % (n, c["reg"][0x40028], c["reg"][0x40038], c["wide"], "; ".join(msg)))
    print("oracle_t40_core_isr_self: %d cases, %d mismatches (%s); old stopped early in %d; objects compared %d; callee calls %s" % (
        a.n, bad, " ".join("%s:%d" % kv for kv in sorted(kinds.items())) or "-", stops, len(set(A.objs) & set(B.objs)),
        " ".join("%s:%d" % kv for kv in sorted(calls.items()))))
    sys.exit(1 if bad or stops else 0)


if __name__ == "__main__":
    main()
