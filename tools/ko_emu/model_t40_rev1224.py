#!/usr/bin/env python3
"""model_t40_rev1224.py OUR_T40_NOINL_O [--n 400] [--seed 1224] [--mutants K]

Model proofs of the 2026-12-24 T40 review fixes for our own functions that have no stock counterpart (openimp #2116):
our function runs in Unicorn (tools/ko_emu, harness of oracle_t40_ho1224.py, ours side only) and its result must equal
the model below, which follows the stock flow; --mutants K single-instruction mutants of the function and of the
helpers it calls (MUTATE) must all make a case differ.
  fmt  regtrace_t40_msca_state_update_channel: scaler output (rsz) = scaler output when the scaler is on, else the
       source window (stock ispcore_pad_event_handle 0x79490..0x794a8 / 0x7861c, tisp_channel_main_attr_set 0x1d450);
       beyond vendor, without scaler and without crop a pix size other than the source scales to pix; the post-scale
       crop (state +28..+34, stock 0x1d46c..0x1d488) is clamped to the scaler output (stock clamps later in
       Tzn_Msca_cfg_load and takes the height from crop_x, 0x6c784) and off when it starts outside it.  Beyond vendor
       (#2541): a crop window (without crop: a scaler output) wider than pix or higher than pix rounded up to 16 lines
       does not fit the buffer sized from pix: -EINVAL, state unchanged.
  open regtrace_tx_isp_open (#2119): like stock tx_isp_open (0x10f00..0x10f18: a non-zero open count only counts up)
       only the first opener builds the shared context; later opens refresh the slot pointers only; under the lock that
       the last release holds for its teardown (#2544).
  busy t40_framechan_reqbufs_busy (#2122): REQBUFS on a streaming channel is -EBUSY like stock frame_channel_reqbufs
       0xe7f0 (lbu 580(s0) & 1 -> -16); the guard tests the call in regtrace_framechan_repair_reqbufs.
  soff t40_framechan_streamoff_idle (#2122): STREAMOFF on a channel that does not stream is -EINVAL like stock
       __frame_channel_vb2_streamoff 0xf5cc (lbu 580(a0) & 1); the guard tests the call in the stream ioctl.
  ring regtrace_framechan_record_qbuf, regtrace_framechan_index_for_phys, regtrace_irq_frame_done_queue_push and
       regtrace_framechan_repair_dqbuf_event in turn (#2122): 1..64 buffers queued, some or all of them done before the
       first DQBUF: every one comes back once, in order, with its index and address (stock: table of 0x40 at +0x118).
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import oracle_t40_fix1224  # noqa: F401  (mutant time limit)
import oracle_t40_ho1224 as H

M16 = 0xffff
NV12 = (0, 10, 0x3231564e)      # pool value, enum value, fourcc
def out_fmt(full, fmt):
    """picture of a frame format: None (no size) or ((source l, t, w, h), (scaler w, h), (crop l, t, w, h))"""
    u = lambda o: struct.unpack_from("<I", fmt, o)[0]; b = lambda o: fmt[o]
    fw, fh = full; sl = stp = 0; sw, sh = fw, fh
    if b(92) and u(104) and u(108) and (u(100) + u(104)) & H.M <= fw and (u(96) + u(108)) & H.M <= fh:
        sl, stp, sw, sh = u(100), u(96), u(104), u(108)
    crop_on = b(52) and u(64) and u(68)
    pw, ph = u(4), u(8)
    if b(72) or (not crop_on and ((pw and pw != sw) or (ph and ph != sh))):
        tw = u(76) or pw or sw; th = u(80) or ph or sh
    else:
        tw, th = sw, sh
    if crop_on and u(60) < tw and u(56) < th:
        cl, ct = u(60), u(56); cw = min(u(64), tw - cl); chh = min(u(68), th - ct)
    else:
        cl = ct = 0; cw, chh = tw, th
    return (sl, stp, sw, sh), (tw, th), (cl, ct, cw, chh)

def g_fmt(r):
    full = r.choice([(1920, 1080), (2560, 1440), (3840, 2160), (r.randrange(0, 4000), r.randrange(0, 2200))])
    if r.random() < 0.05: full = (0, r.randrange(100))
    f = bytearray(r.randbytes(112))
    def w(o, v): struct.pack_into("<I", f, o, v & 0xffffffff)
    fw, fh = full
    pw = r.choice([0, fw, fw // 2, 1280, 640, r.randrange(0, 4000)]); ph = r.choice([0, fh, fh // 2, 720, 360, r.randrange(0, 2200)])
    w(4, pw); w(8, ph)
    f[52] = r.choice([0, 1, 1]); f[53:56] = b"\0\0\0"
    w(56, r.choice([0, 0, r.randrange(0, 2200)])); w(60, r.choice([0, 0, r.randrange(0, 4000)]))
    w(64, r.choice([0, pw, r.randrange(0, 4000)])); w(68, r.choice([0, ph, r.randrange(0, 2200)]))
    f[72] = r.choice([0, 0, 1]); f[73:76] = b"\0\0\0"
    w(76, r.choice([0, 1280, 640, r.randrange(0, 4000)])); w(80, r.choice([0, 720, 360, r.randrange(0, 2200)]))
    f[92] = r.choice([0, 0, 1]); f[93:96] = b"\0\0\0"
    w(96, r.choice([0, r.randrange(0, 600)])); w(100, r.choice([0, r.randrange(0, 900)]))
    w(104, r.choice([fw, fw // 2, r.randrange(0, 4000)])); w(108, r.choice([fh, fh // 2, r.randrange(0, 2200)]))
    # crop near the edges of the scaler output
    if r.random() < 0.3:
        tw = struct.unpack_from("<I", f, 76)[0] if f[72] else fw; th = struct.unpack_from("<I", f, 80)[0] if f[72] else fh
        x = r.choice([0, tw - 1, tw, tw + 1, r.randrange(0, tw + 2)]) if tw else 0
        y = r.choice([0, th - 1, th, th + 1, r.randrange(0, th + 2)]) if th else 0
        w(60, x); w(56, y); w(64, r.choice([tw - x, tw - x + 1, tw - x - 1])); w(68, r.choice([th - y, th - y + 1, th - y - 1]))
    # the buffer at and around the size of the picture (#2541): equal, one short, the 16-line round-up and one past it
    if r.random() < 0.7:
        _, _, (_, _, ow, oh) = out_fmt(full, f)
        w(4, max(0, ow + r.choice([0, 0, 0, 0, 1, -1, 64]))); w(8, max(0, r.choice([oh, oh, oh, oh - 1, oh - 15, oh - 16, oh & ~15, (oh & ~15) - 1, (oh & ~15) + 1])))
    w(12, r.choice([*NV12, NV12[2], 0x3132564e, 0x56595559, 0x33424752, r.randrange(1 << 32)]))   # NV12, NV21, YUYV, RGB3, any
    return {"ch": r.choice([0, 1, 2, 2, 3, -1]), "full": full, "fmt": bytes(f), "st": r.randbytes(0x744)}

def x_fmt(c):
    """expected (return value, mscaler_s0 bytes)"""
    ch = c["ch"]; st = bytearray(c["st"]); u = lambda o: struct.unpack_from("<I", c["fmt"], o)[0]
    if ch < 0 or ch >= 3: return (-22 & H.M, bytes(st), 0, ())
    fw, fh = c["full"]
    (sl, stp, sw, sh), (tw, th), (cl, ct, cw, chh) = out_fmt(c["full"], c["fmt"])
    az = (("az", sl, stp, sw, sh),)
    lines = (u(8) + 15) & ~15 & H.M if u(12) in NV12 else u(8)        # only the NV12 buffer is rounded up (#2589)
    if not tw or not th or cw > u(4) or chh > lines: return (-22 & H.M, bytes(st), 0, az)
    p16 = lambda o, v: struct.pack_into("<H", st, o, v & M16)
    p16(0, fw); p16(2, fh); q = ch * 616; st[q + 8] = 1
    for o, v in ((10, th), (12, tw), (20, sl), (22, stp), (24, sw), (26, sh), (28, cl), (30, ct), (32, cw), (34, chh)): p16(q + o, v)
    return (0, bytes(st), 1, az)

def h_az(self, _):
    """t40_az_override(ch, full_w, full_h, &left, &top, &width, &height) without an AutoZoom window: logs the four
    values it reads through the pointers (a wrong pointer reads something else)"""
    p = (self.a(4)[3],) + struct.unpack("<3I", self.e.read(self.g(H.UC_MIPS_REG_SP) + 16, 12)); self.a(4)
    self.log.append(("az",) + tuple(H.r32(self.e.read(x, 4)) for x in p))
    return (0, self.g(H.UC_MIPS_REG_V1))

def h_dims(self, _):
    ch, wp, hp = self.a(3)
    fw, fh = self.c["full"] if ch == self.c["ch"] & H.M else (0, 0)     # the channel's own input only
    if wp: self.e.write(wp, struct.pack("<I", fw))
    if hp: self.e.write(hp, struct.pack("<I", fh))
    return (0, self.g(H.UC_MIPS_REG_V1))

OPEN_CNT = "regtrace_tx_isp_open_count"
def g_open(r):
    return {"cnt": r.choice([0, 0, 1, 2, 7, 0xffffffff, r.randrange(1 << 31)]), "file": r.random() < 0.9,
            "pid": r.randrange(1, 1 << 15), "comm": bytes(r.choice(b"abcdefghijklmnop") for _ in range(r.randrange(1, 15)))}
def x_open(c):
    n = (c["cnt"] + 1) & H.M
    line = "tx_isp_t40_recovered: open /dev/tx-isp pid=%d comm=%s\n" % (c["pid"], c["comm"].decode())
    return (0, n, ("mutex_lock", "regtrace_prepare_tx_isp_context" if n == 1 else "regtrace_sync_tx_isp_slots", "mutex_unlock", line), c["file"])
def run_open(S, f, c):
    e = S.e; e.heap_reset(); S.c = c; S.log = []; S.objs = []; S.late = {}
    e.write(e.symaddr[OPEN_CNT], struct.pack("<I", c["cnt"])); ctx = e.symaddr["regtrace_tx_isp_context"]
    tk = bytearray(0x400); struct.pack_into("<I", tk, 512, c["pid"]); tk[812:812 + 16] = c["comm"].ljust(16, b"\0")
    task = S.new(bytes(tk)); ti = S.new(struct.pack("<I", task) + bytes(0x60)); e.gp = ti  # current
    fl = S.new(bytes(0x100)) if c["file"] else 0
    r = e.call(f["fn"], 0, fl)
    if r.stop is not None: return ("stop", r.stop)
    if S.g(H.UC_MIPS_REG_SP) != H.STACK_TOP - 0x1000: return ("stop", "stack pointer not restored")
    pd = fl and ctx + 0x0c in struct.unpack("<64I", e.read(fl, 0x100))      # file->private_data = context + 0x0c
    return (S.g(H.UC_MIPS_REG_V0), H.r32(e.read(e.symaddr[OPEN_CNT], 4)), tuple(x[-1] if x[0] in ("printk", "t40_printk") else x[0] for x in S.log), bool(pd))

def g_busy(r): return {"ctx": r.randbytes(0x400)}
def x_busy(c): return (c["ctx"][0x244] & 1,)
def run_busy(S, f, c):
    e = S.e; e.heap_reset(); S.c = c; S.log = []; S.objs = []; S.late = {}
    r = e.call(f["fn"], S.new(c["ctx"]))
    if r.stop is not None: return ("stop", r.stop)
    return (S.g(H.UC_MIPS_REG_V0) & 0xff,)

def x_soff(c): return (0 if c["ctx"][0x244] & 1 else 1,)

def g_ring(r):
    n = r.choice([1, 3, 8, 9, 12, 16, 17, 33, 63, 64, 64]); ix = list(range(n)); r.shuffle(ix); base = 0x04000000 + 0x1000 * r.randrange(4096)
    return {"ch": r.randrange(3), "n": n, "order": ix[:r.choice([n, n, n, r.randrange(1, n + 1)])], "phys": [base + 0x100000 * i for i in range(n)], "len": 0x1000 * r.randrange(1, 200)}
def x_ring(c): return tuple((0, i, c["phys"][i]) for i in c["order"]) + ((-61 & H.M,),)
def h_copy_user(S):
    """inline copy_{from,to}_user: (to, from, n), bytes left come back in a2, v0 / v1 stay"""
    e = S.e; to, frm, n = S.a(3); e.write(to, e.read(frm, n)); e.set_reg(H.UC_MIPS_REG_A2, 0)
    return (S.g(H.UC_MIPS_REG_V0), S.g(H.UC_MIPS_REG_V1))
def ring_mutants(S, differs):
    """the limits of the fix: every 'below 64' test and every 'mod 64' of the ring functions put back to 8 / 16 must show;
    left out: code that no case runs (a break there changes nothing: the overflow leg) and the clamp test of the count (above 64)"""
    e = S.e; k = n = 0; alive = []
    for fn in f_ring:
        a = e.symaddr[fn]; size = next(s["st_size"] for s in e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == fn)
        for o in range(0, size, 4):
            w = H.r32(e.read(a + o, 4)); op, imm = w >> 26, w & 0xffff
            m = 8 if op == 0x0b and imm == 0x40 else 0xf if op == 0x0c and imm == 0x3f else None
            if m is None: continue
            def put(v): e.write(a + o, struct.pack("<I", v)); e.uc.ctl_remove_cache(a + o, a + o + 4)
            put(0x0d); ran = differs(); put(w & 0xffff0000 | m)
            if not ran: put(w); continue
            n += 1
            if differs(): k += 1
            else: alive.append("%s+%x" % (fn, o))
            put(w)
    return k, n, alive
f_ring = ("regtrace_framechan_record_qbuf", "regtrace_framechan_index_for_phys", "regtrace_irq_frame_done_queue_push",
          "regtrace_irq_frame_done_queue_pop_ts", "regtrace_framechan_repair_dqbuf_event")
def run_ring(S, f, c):
    e = S.e; e.heap_reset(); S.c = c; S.log = []; S.objs = []; S.late = {}; ch = c["ch"]; A = e.symaddr
    e.gp = S.new(bytes(0x80))               # current_thread_info: preempt_count 0
    for k in ("head", "tail", "count"): e.write(A["regtrace_irq_frame_done_queue_" + k], bytes(16))
    e.write(A["regtrace_framechan_qbuf_count"], bytes(16)); arg = S.new(bytes(0x80)); out = []
    def call(fn, *a):
        r = e.call(fn, *a)
        if r.stop is not None: raise RuntimeError(r.stop)
        return S.g(H.UC_MIPS_REG_V0)
    try:
        for i in range(c["n"]): call("regtrace_framechan_record_qbuf", ch, i, c["phys"][i], c["len"])
        for i in c["order"]: call("regtrace_irq_frame_done_queue_push", ch, c["phys"][i], 0, call("regtrace_framechan_index_for_phys", ch, c["phys"][i]))
        for _ in range(len(c["order"]) + 1):
            e.write(arg, bytes(0x80)); v = call(f["fn"], ch, arg, 0)
            out.append((v,) if v else (v, H.r32(e.read(arg, 4)), H.r32(e.read(arg + 52, 4))))
    except RuntimeError as x: return ("stop", str(x))
    return tuple(out)

FNS = {"fmt": dict(fn="regtrace_t40_msca_state_update_channel", gen=g_fmt, expect=x_fmt,
                   traps=("regtrace_sensor_dimensions", "t40_az_override"),
                   mutate=("regtrace_t40_msca_target", "regtrace_t40_msca_crop_on", "regtrace_t40_msca_geometry", "regtrace_t40_msca_fits")),
       "open": dict(fn="regtrace_tx_isp_open", gen=g_open, expect=x_open, run=run_open, logprint=1,
                    traps=("regtrace_prepare_tx_isp_context", "regtrace_sync_tx_isp_slots")),
       "busy": dict(fn="t40_framechan_reqbufs_busy", gen=g_busy, expect=x_busy, run=run_busy, traps=()),
       "soff": dict(fn="t40_framechan_streamoff_idle", gen=g_busy, expect=x_soff, run=run_busy, traps=()),
       "ring": dict(fn="regtrace_framechan_repair_dqbuf_event", gen=g_ring, expect=x_ring, run=run_ring, n=40, sub=12, mutants=ring_mutants,
                    traps=("regtrace_get_framechan_format", "regtrace_fill_tisp_buffer_words", "regtrace_framechan_uv_offset", "regtrace_frame_stamp", "regtrace_framechan_dma_sync_phys"))}

MINE = "fmt,open,busy,soff,ring"          # the model rows of the fixes in this tree (check_t40_rev1224.sh counts them)
CNT = "regtrace_t40_msca_state_update_count"
def run(S, f, c):
    e = S.e; e.heap_reset(); S.c = c; S.log = []; S.objs = []; S.late = {}
    e.write(e.symaddr["mscaler_s0"], c["st"]); e.write(e.symaddr[CNT], b"\0" * 4); fmt = S.new(c["fmt"])
    r = e.call(f["fn"], c["ch"] & H.M, fmt, 0)
    if r.stop is not None: return ("stop", r.stop)
    if S.g(H.UC_MIPS_REG_SP) != H.STACK_TOP - 0x1000: return ("stop", "stack pointer not restored")
    return (S.g(H.UC_MIPS_REG_V0), e.read(e.symaddr["mscaler_s0"], 0x744), H.r32(e.read(e.symaddr[CNT], 4)), tuple(S.log))

def main():
    ap = argparse.ArgumentParser(); ap.add_argument("ours"); ap.add_argument("--n", type=int, default=400)
    ap.add_argument("--seed", type=int, default=1224); ap.add_argument("--mutants", type=int, default=0); ap.add_argument("--only", default=MINE); a = ap.parse_args(); rc = 0
    for key, f in FNS.items():
        if a.only and key not in a.only.split(","): continue
        S = H.Side(a.ours, f["traps"], True)
        if f.get("logprint"): S.ours = False          # our own trace line is the thing compared here
        S.e.hle["regtrace_sensor_dimensions"] = lambda _, S=S: h_dims(S, _)
        S.e.hle["t40_az_override"] = lambda _, S=S: h_az(S, _)
        S.e.hle["__copy_user"] = lambda _, S=S: h_copy_user(S)
        for p in ("printk", "t40_printk"):          # our own trace line only (its arguments are the state written)
            if p in S.e.hle and not f.get("logprint"): S.e.hle[p] = lambda _, S=S: (0, S.g(H.UC_MIPS_REG_V1))
        rnd = random.Random(a.seed); cases = []; bad = 0
        n = min(a.n, f.get("n", a.n))
        for k in range(n):
            c = f["gen"](rnd); c["seed"] = a.seed * 100000 + k; cases.append(c)
            got = f.get("run", run)(S, f, c); want = f["expect"](c)
            if got != want:
                bad += 1
                if bad <= 3: print("%s case %d differs: got %s want %s" % (f["fn"], k, str(got[:2])[:80], str(want[:2])[:80]))
        print("model_t40_rev1224 %s/%s: %d cases, %d mismatches" % (key, f["fn"], n, bad)); rc |= 1 if bad else 0
        if a.mutants and not bad:
            sub = cases[:f.get("sub", 150)]
            differs = lambda: any(f.get("run", run)(S, f, c) != f["expect"](c) for c in sub)
            k_ = n_ = 0; alive = []; tmo = False
            if "mutants" in f: k_, n_, alive = f["mutants"](S, differs)
            for fn in () if "mutants" in f else (f["fn"],) + f.get("mutate", ()):     # H.mutants returns (killed, n, alive, hung) since #1820 (#2207)
                kk, nn, al, hg, cp = H.mutants(S, fn, a.mutants, random.Random(a.seed), differs, {}); k_ += kk; n_ += nn; alive += [fn + x for x in al]
                if hg or cp: print("model_t40_rev1224 %s: hung %d, capped %d of %d: %s" % (fn, len(hg), len(cp), nn, " ".join(hg + cp)))
                if (len(hg) + len(cp)) * 4 > nn: tmo = True    # same 25 % runaway rule (hung + capped) as the harness
            print("model_t40_rev1224 %s/%s: mutants %d of %d killed; alive: %s" % (key, f["fn"], k_, n_, " ".join(alive) or "-"))
            if not k_ or alive or tmo: rc |= 2
    sys.exit(rc)

if __name__ == "__main__":
    main()
