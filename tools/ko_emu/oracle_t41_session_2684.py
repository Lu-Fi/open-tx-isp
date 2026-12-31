#!/usr/bin/env python3
"""oracle_t41_session_2684.py VENDOR_T41_KO|- OUR_T41_NOINL_O

Order of the T41 input start and the channel state after a close (openimp #2684, #2685), stock against ours in Unicorn.
input:  two sessions of video stream-on (tx_isp_video_s_stream), first output start (ispcore_frame_channel_streamon),
        stream-off, with a real CSI device.  Every write to the CSI receiver window is logged with the step it came from.
        Stock: one pass at stream-on in every session, none at the output start.
bypass: the same with ours' start of a bypassed channel (t41_bypass_input_start; no stock twin, must write nothing).
close:  frame_channel_release with the channel in state 1, 2, 3 and 4.  Stock leaves 1 (tx-isp was closed first) and 2
        alone and makes 4 -> 2.  Ours also makes 3 -> 2, because its open refuses state 3 (beyond the vendor).
Only the CSI is a real child here; the VIC and sensor calls and the output's own MSCA work are not part of the comparison.
"""
import os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_MEM_WRITE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_V1

KVA = 0x81000000; KSZ = 0x10000
VDEV, CSI, OPS, VOPS, ATTR, PAD, CHAN, UARG, FCH, FILE = (KVA + 0x1000 * i for i in range(10)); CREG, PHY = KVA + 0xb000, KVA + 0xd000
QUIET = ("isp_printf", "printk", "t41_note", "t41_fr", "t41_heapwatch_mark", "__private_spin_lock_irqsave", "private_spin_unlock_irqrestore",
         "private_mutex_lock", "private_mutex_unlock", "private_mdelay", "private_msleep", "tisp_channel_main_start", "tisp_msca_addr_fifo_write",
         "t41_msca_finish_enable", "t41_sensor_fps_reapply", "ispcore_frame_channel_set_fmt", "t41_msca_zoom_impose", "t41_apply_stock_awb_stats_profile",
         "t41_apply_stock_awb_gains", "t41_apply_stock_spatial_profile", "t41_apply_stock_cdns_profile", "t41_apply_stock_adr_profile",
         "t41_tmo_stream_start", "t41_tmo_stream_stop", "t41_start_isp_fw_thread_late", "t41_capture_register_snapshot", "system_reg_read",
         "system_reg_write", "tx_isp_t41_frame_channel_streamoff", "__frame_channel_vb2_streamoff", "__vb2_queue_free")


class Side:
    def __init__(self, path):
        self.e = e = KoEmu(path, max_insns=400_000); e._regions = lambda: []; e.uc.mem_map(KVA & 0x1fffffff, KSZ); e.uc.mem_map(0, 0x1000)   # page 0: thread_info (gp = 0), addr_limit 0
        self.log = []; self.step = ''; self.gate = 0
        keep = lambda f: lambda e_: (f(), e_.get_reg(UC_MIPS_REG_V1))
        for n in QUIET: self.hook(n, keep(lambda: 0))
        for n in ("copy_from_user", "private_copy_from_user", "__copy_user", "__copy_from_user"): self.hook(n, keep(self.copy))
        # the emulator's stack and code are not at kernel addresses
        self.hook("t41_kernel_data_ptr", keep(lambda: int(0x1000 <= e.get_reg(UC_MIPS_REG_A0) < 0xfffff000)))
        # the gate of tx_isp_t41_capture_gate.c: the first output of a running input gets 1
        self.hook("tx_isp_t41_capture_start_begin", keep(lambda: 0 if self.gate else 1)); self.hook("tx_isp_t41_capture_start_end", keep(self.started))
        e.uc.hook_add(UC_HOOK_MEM_WRITE, lambda uc, t, a, n, v, u: self.log.append((self.step, (a & 0x1fffffff) - (CREG & 0x1fffffff), v & 0xffffffff)), None, CREG & 0x1fffffff, (CREG & 0x1fffffff) + 0x1ff)
        w = lambda a, v: e.write(a, struct.pack("<I", v)); self.w = w
        w(VDEV + 60, CSI); w(CSI + 252, OPS); w(OPS + 4, VOPS); w(VOPS, e.symaddr["csi_video_s_stream"])
        w(CSI + 0x10c, CSI); w(CSI + 0xe8, CREG); w(CSI + 0x190, PHY)
        for v in range(3): w(CSI + 0x148 + 0x60 * v, ATTR)
        w(ATTR + 0x14, 1); e.write(ATTR + 0x29, b"\2"); w(ATTR + 0x1c, 800); w(PAD + 0x20, CHAN); w(CHAN + 0x74, 0)
    def hook(self, n, f):
        e = self.e; e.hle[n] = f
        for k, a in e.symaddr.items():
            if k == n or k.startswith(n + "@"): e.stubname[a] = n
    def copy(self): e = self.e; e.write(e.get_reg(UC_MIPS_REG_A0), e.read(e.get_reg(UC_MIPS_REG_A1), e.get_reg(UC_MIPS_REG_A2))); e.set_reg(UC_MIPS_REG_A2, 0); return 0   # __copy_user: rest in a2
    def started(self): self.gate |= self.e.get_reg(UC_MIPS_REG_A1) == 0; return 0
    def call(self, fn, *a):
        r = self.e.call(fn, *a)
        if r.stop is not None: sys.exit("oracle: %s stopped: %s" % (fn, r.stop))
        return r
    def sessions(self, output):
        w = self.w; self.log = []; self.gate = 0
        for s in (1, 2):
            w(CSI + 0x174, 3); w(CSI + 0x19c, 0); self.e.write(CREG, bytes(0x200))   # powered up again: no receiver active
            self.step = "session %d stream-on" % s; w(UARG, 1); w(UARG + 4, 0); self.call("tx_isp_video_s_stream", VDEV, UARG)
            self.step = "session %d output" % s; self.e.write(PAD + 7, b"\3"); w(CHAN + 0x80, 3); self.call(output, *((PAD,) if "channel" in output else ()))
            self.step = "session %d stream-off" % s; w(UARG, 0); self.call("tx_isp_video_s_stream", VDEV, UARG); self.gate = 0
        return self.log
    def close(self, st): self.w(FILE + 136, FCH); self.w(FCH + 0x2f4, st); self.call("frame_channel_release", 0, FILE, 0); return struct.unpack("<I", self.e.read(FCH + 0x2f4, 4))[0]


def main():
    want = [("session %d stream-on" % s, r, v) for s in (1, 2) for r, v in ((8, 0xffffffff), (12, 0xffffffff), (16, 0xffffffff), (12, 0), (4, 1), (0x100, 3), (0x28, 0xffffffff), (0x2c, 0xffffffff), (12, 1))]
    sc = {1: 1, 2: 2, 3: 3, 4: 2}; bad = 0; O = Side(sys.argv[2])
    if sys.argv[1] != "-":
        V = Side(sys.argv[1]); v = V.sessions("ispcore_frame_channel_streamon"); vc = {s: V.close(s) for s in sc}
        if v != want or vc != sc: sys.exit("oracle: the vendor run is not the model: %s %s" % (v, vc))
    for name, fn in (("input", "ispcore_frame_channel_streamon"), ("bypass", "t41_bypass_input_start")):
        o = O.sessions(fn)
        if o != want:
            bad += 1; n = {}
            for x in o: n[x[0]] = n.get(x[0], 0) + 1
            print("%s: CSI writes per step: ours %s, want 9 at each stream-on" % (name, n))
    oc = {s: O.close(s) for s in sc}; sc[3] = 2
    if oc != sc: bad += 1; print("close: state before: after = %s, want %s" % (oc, sc))
    print("oracle_t41_session_2684: vendor %s, %d of 3 parts differ" % ("run" if sys.argv[1] != "-" else "not run", bad)); sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
