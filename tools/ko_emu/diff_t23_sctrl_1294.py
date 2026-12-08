#!/usr/bin/env python3
"""diff_t23_sctrl_1294.py OEM.ko OUR.o [--n 400] [--seed 1]

openimp #1294: the seven image controls of the T23 apical_isp_core_ops_s_ctrl (brightness, contrast,
saturation, sharpness, BCSH hue, highlight depress, backlight compensation) vs the vendor tx-isp-t23.ko
in Unicorn (ko_emu).  The vendor reads the sensor mbus code at core->(+0)->+212->+244 (a fake core chain
is passed as $a0); ours reads regtrace_t23_source_sensor_mbus_code (written before each call, $a0 = 0 as
our callers pass).  The setters are trapped on both sides (ours: the inlined wrappers' callees
tisp_bcsh_brightness / tisp_bcsh_s_hue) and recorded as (name, $a0, $a1); isp_printf as (level, text).
Compared per case: return value and the call sequence.  Not compared: the vendor's shadow words at
core+16236..16532 (ours keeps them in the BCSH state that g_ctrl reads back through tisp_get_*)."""
import argparse, os, random, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_V0, UC_MIPS_REG_PC, UC_MIPS_REG_RA

IDS = [0x980900, 0x980901, 0x980902, 0x98091b, 0x8000101, 0x800002a, 0x8000037]
MBUS = [0x2011, 0x3007, 0x3001, 0x300f, 0x2010, 0x2012, 0x2008, 0]
VALS = [0, 1, 127, 128, 255, 256, 257, 0x1234, 0xffff, 0x7fffffff, 0x80000000, 0xffffffff]
KBUF = 0x80100000          # our s_ctrl accepts only kernel-segment pointers (regtrace_t23_valid_ptr)
KPHYS = KBUF & 0x1fffffff  # Unicorn maps KSEG0 onto the physical address
VTRAP = {"tisp_set_brightness": "brightness", "tisp_set_contrast": "contrast", "tisp_set_saturation": "saturation",
         "tisp_set_sharpness": "sharpness", "tisp_set_bcsh_hue": "hue", "tisp_s_Hilightdepress": "hilight",
         "tisp_s_BacklightComp": "backlight", "isp_printf": "isp_printf"}
# ours: the wrappers tisp_set_* may be inlined into s_ctrl, so their callees are trapped too; tisp_set_sharpness
# calls tisp_dmsc_sharpness_set(value, 0) (recorded as the wrapper call (0, value)).
OTRAP = {"tisp_set_brightness": "brightness", "tisp_bcsh_brightness": "brightness",
         "tisp_set_contrast": "contrast", "tisp_bcsh_contrast": "contrast",
         "tisp_set_saturation": "saturation", "tisp_bcsh_saturation": "saturation",
         "tisp_set_sharpness": "sharpness", "tisp_dmsc_sharpness_set": "sharpness/swap",
         "tisp_set_bcsh_hue": "hue", "tisp_bcsh_s_hue": "hue", "tisp_s_Hilightdepress": "hilight",
         "tisp_s_BacklightComp": "backlight", "isp_printf": "isp_printf", "printk": "printk"}


class Side:
    def __init__(self, path, traps):
        self.e = KoEmu(path); self.calls = []
        self.e.uc.mem_map(KPHYS, 0x10000)
        self.names = {}
        for sym, tag in traps.items():
            a = self.e.symaddr.get(sym)
            if a is None:
                continue
            self.names[a] = tag
            self.e.uc.hook_add(UC_HOOK_CODE, self._trap, begin=a, end=a)

    def _cstr(self, a):
        try:
            b = self.e.read(a, 96)
        except Exception:
            return "<bad %#x>" % a
        return b.split(b"\0")[0].decode("latin1")

    def _trap(self, uc, addr, size, ud):
        tag = self.names[addr]; a0 = self.e.get_reg(UC_MIPS_REG_A0); a1 = self.e.get_reg(UC_MIPS_REG_A1)
        if tag in ("isp_printf", "printk"):
            self.calls.append((tag, a0, self._cstr(a1)) if tag == "isp_printf" else (tag, self._cstr(a0)))
        elif tag == "hue":
            # tisp_bcsh_s_hue(int, char): our caller sign-extends the char, the vendor wrapper zero-extends
            # (andi a1,0xff); both callees use only the low byte ((uint8_t)hue / andi), so compare that byte
            self.calls.append((tag, a0, a1 & 0xff))
        elif tag.endswith("/swap"):
            self.calls.append((tag[:-5], a1, a0))
        else:
            self.calls.append((tag, a0, a1))
        self.e.set_reg(UC_MIPS_REG_V0, 0)
        self.e.set_reg(UC_MIPS_REG_PC, self.e.get_reg(UC_MIPS_REG_RA))


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("ko"); ap.add_argument("obj")
    ap.add_argument("--n", type=int, default=400); ap.add_argument("--seed", type=int, default=1)
    a = ap.parse_args(); rnd = random.Random(a.seed)
    v = Side(a.ko, VTRAP); o = Side(a.obj, OTRAP)
    mb = o.e.symaddr.get("regtrace_t23_source_sensor_mbus_code")
    if mb is None:
        raise SystemExit("regtrace_t23_source_sensor_mbus_code not in %s" % a.obj)
    cases = [(i, m, x) for i in IDS for m in MBUS for x in VALS]
    cases += [(rnd.choice(IDS), rnd.choice(MBUS + [rnd.getrandbits(16)]), rnd.getrandbits(32)) for _ in range(a.n)]
    bad = 0; shown = 0; yuv_skips = 0; hue_err = 0
    for cid, mbus, val in cases:
        # vendor: core chain core->(+0) = X, X+212 = Y, Y+244 = mbus; ctrl {id, value}
        v.e.heap_reset(); v.calls = []
        y = v.e.alloc(256); v.e.write(y + 244, mbus.to_bytes(4, "little"))
        x = v.e.alloc(256); v.e.write(x + 212, y.to_bytes(4, "little"))
        core = v.e.alloc(16640); v.e.write(core, x.to_bytes(4, "little"))
        v.e.write(KPHYS, cid.to_bytes(4, "little") + val.to_bytes(4, "little"))
        rv = v.e.call("apical_isp_core_ops_s_ctrl", core, KBUF, 0)
        # ours: a0 = 0 (both callers), the mbus code from the bound sensor attr
        o.e.heap_reset(); o.calls = []
        o.e.write(mb, mbus.to_bytes(4, "little"))
        o.e.write(KPHYS, cid.to_bytes(4, "little") + val.to_bytes(4, "little"))
        ro = o.e.call("apical_isp_core_ops_s_ctrl", 0, KBUF, 0)
        ok = rv.stop is None and ro.stop is None and rv.v0 == ro.v0 and v.calls == o.calls
        if mbus == 0x2011 and cid in IDS[:4] and not v.calls:
            yuv_skips += 1
        if cid == 0x8000101 and val >= 256 and rv.v0 == 0xffffffff:
            hue_err += 1
        if not ok:
            bad += 1
            if shown < 4:
                shown += 1
                print("MISMATCH id=%#x mbus=%#x val=%#x: vendor v0=%#x stop=%s calls=%s | ours v0=%#x stop=%s calls=%s"
                      % (cid, mbus, val, rv.v0, rv.stop, v.calls, ro.v0, ro.stop, o.calls))
    print("t23 s_ctrl image controls (#1294): %d cases, %d mismatches (vendor YUV skips %d, hue -1 %d)"
          % (len(cases), bad, yuv_skips, hue_err))
    sys.exit(1 if bad or not yuv_skips or not hue_err else 0)


if __name__ == "__main__":
    main()
