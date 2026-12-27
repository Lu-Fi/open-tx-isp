#!/usr/bin/env python3
"""oracle_t40_csi_first_start_2558.py VENDOR_T40_KO OUR_T40_NOINL_O

T40 CSI: probe -> first stream -> stop -> second stream on ONE device block, as after a restart (openimp #2558).
Stock runs tx_isp_csi_probe (0x81d0), csi_phy_start (0x88b8), csi_core_ops_init(off) (0x856c), csi_phy_start; ours runs
tx_isp_csi_probe and regtrace_t40_csi_stream_direct(on / off / on), the path the driver streams through.
The device block is what the probe left: no counter is preset.  Compared per start: the values the CSI interface register
(+0x0c) goes through, and after every step the words +0x264..+0x278 (sensor event payload), the open count
+0x27c and the interface count +0x280.  The remaining CSI / PHY writes are not compared here.
Nothing of the vendor module is stored here.
"""
import os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_V1

ZERO = ("isp_printf", "printk", "t40_printk", "__private_spin_lock_irqsave", "private_spin_unlock_irqrestore",
        "private_spin_lock_init", "private_raw_mutex_init", "private_platform_set_drvdata", "tx_isp_subdev_init", "regtrace_fr_mark",
        "regtrace_t40_apply_stock_csi_phy_overrides")

MARK = 0x5a5a5a5a   # in +0x0c before every step: still there afterwards = the register was not written


class Side:
    def __init__(self, path, ours):
        self.e = e = KoEmu(path, max_insns=400_000); self.ours = ours; self.dev = 0; self.w = None; self.reg0 = 0
        def put(name, h):
            e.hle[name] = h
            if name in e.symaddr: e.stubname[e.symaddr[name]] = name
        v1 = lambda: e.get_reg(UC_MIPS_REG_V1)
        for n in ZERO: put(n, lambda _: (0, v1()))
        put("private_msleep", self.h_sleep)
        if ours: put("regtrace_is_kernel_ptr", lambda _: (int(e.get_reg(UC_MIPS_REG_A0) != 0), v1()))    # the heap is not in kseg0
        put("private_kmalloc", self.h_alloc); put("memset", self.h_memset)
        put("private_request_mem_region", lambda _: (self.res, v1())); put("private_ioremap", lambda _: (self.phy, v1()))
    def h_sleep(self, _):
        self.see(); return (0, self.e.get_reg(UC_MIPS_REG_V1))
    def see(self):                            # the interface register at every sleep and at the end, repeats dropped
        v = self.r32(self.reg0 + 0x0c)
        if self.w is not None and self.w[-1:] != [v]: self.w.append(v)
    def h_alloc(self, _):
        self.dev = self.e.alloc(self.e.get_reg(UC_MIPS_REG_A0)); return (self.dev, self.e.get_reg(UC_MIPS_REG_V1))
    def h_memset(self, _):
        d = self.e.get_reg(UC_MIPS_REG_A0); self.e.write(d, bytes([self.e.get_reg(UC_MIPS_REG_A1) & 255]) * self.e.get_reg(UC_MIPS_REG_A2))
        return (d, self.e.get_reg(UC_MIPS_REG_V1))
    def r32(self, a): return struct.unpack("<I", self.e.read(a, 4))[0]
    def w32(self, a, v): self.e.write(a, struct.pack("<I", v))
    def call(self, fn, *a):
        r = self.e.call(fn, *a)
        if r.stop is not None: sys.exit("%s %s stopped: %s" % ("ours" if self.ours else "stock", fn, r.stop))
        return r.v0
    def run(self, idx, lanes, clk):
        e = self.e; e.heap_reset(); out = []
        e.gp = e.alloc(64, bytes(64))          # current_thread_info(): the start path reads the preempt count
        self.res = e.alloc(32, struct.pack("<8I", 0x10022000, 0x10022fff, *[0] * 6)); self.phy = e.alloc(4096, bytes(4096))
        pdev = e.alloc(256, bytes(256)); self.w32(pdev + 92, e.alloc(8, bytes(8)))
        self.call("tx_isp_csi_probe", pdev); d = self.dev
        regs = [e.alloc(4096, bytes(4096)) for _ in range(2)]
        for k in range(2): self.w32(d + 0xe8 + 4 * k, regs[k])
        at = bytearray(0x200); at[0x14:0x18] = struct.pack("<I", 1); at[0x1c:0x20] = struct.pack("<I", clk); at[0x28] = idx; at[0x29] = lanes
        self.w32(d + 0x148, e.alloc(len(at), bytes(at))); self.w32(d + 0x234, 3)
        self.reg0 = regs[0]
        off = e.alloc(8, bytes(8))
        for step in ("start", "stop", "start"):
            self.w32(self.reg0 + 0x0c, MARK); self.w = []
            if self.ours:
                rv = self.call("regtrace_t40_csi_stream_direct", d, 0, int(step == "start"))
                if rv: sys.exit("ours returned %#x at %s: the harness does not reach the stream path" % (rv, step))
            elif step == "start": self.call("csi_phy_start", d, 0)
            else: self.call("csi_core_ops_init", d, off); self.w32(d + 0x234, 3)
            self.see(); out.append((step, tuple(self.w) if step == "start" else None, struct.unpack("<8I", e.read(d + 0x264, 32))))
        return out


def main():
    V = Side(sys.argv[1], 0); O = Side(sys.argv[2], 1); bad = n = 0
    for idx in (0, 1):
        for lanes in (1, 2, 4):
            for clk in (200, 450, 800, 1500):
                n += 1; v = V.run(idx, lanes, clk); o = O.run(idx, lanes, clk)
                if v[0][1] != (0, 1): sys.exit("stock first start wrote %s, the harness is wrong" % (v[0][1],))
                if v != o:
                    bad += 1
                    if bad == 1:
                        for x, y in zip(v, o):
                            if x != y: print("MISMATCH csi %d lanes %d clk %d\n  stock %s\n  ours  %s" % (idx, lanes, clk, x, y))
    print("t40 csi first start: %d cases, %d mismatches" % (n, bad)); print("RESULT: %s" % ("FAIL" if bad else "PASS")); sys.exit(bad > 0)


if __name__ == "__main__":
    main()
