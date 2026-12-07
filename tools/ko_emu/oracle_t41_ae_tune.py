#!/usr/bin/env python3
"""oracle_t41_ae_tune.py STOCK_T41_KO DUMP [DUMP ...]

openimp #1259: replay oracle for the vendor AE step.  Stock tisp_ae_tune (tx-isp-t41.ko md5 10534b89, nm 0x266d8,
with its callees tisp_ae_long_target, tisp_ae_ev_alloc_calc, tisp_ae_ev_list_alloc_calc, fix_point_*) runs in
Unicorn on AE inputs recorded on a camera and is compared with what our generated vae_tisp_ae_tune
(driver/t41/tx_isp_t41_vae_gen.inc) wrote on the camera from the same inputs.

DUMP: /proc/ae1259dump of a module built with -DT41_AE_TUNE_DUMP (driver/t41/tx_isp_t41_vae.h): after
`echo N > /sys/module/tx_isp_t41/parameters/ae1259_arm` it keeps the two tisp_ae_tune calls before the next
start-EV re-seed (AE state +8566 == 0, e.g. an AE comp change) and the calls from the re-seed on, N records in
all.  Each record = before + after image (14720 bytes each) of: header (seq, channel, metered luma, pointers),
the two u64 tisp_ae_weight_mean outputs, ae_info[ch], AE bank (2320), AE state (9752), ae_info[ch][2] (452),
ae_cache[ch] (1672), sensor_ctrl_main (424).  The blocks are moved to fixed low addresses (pointer words into
them are relocated); the sensor callbacks point at the stock sensor_* functions.  Compared per record: every
word of state, bank, cache, info[2] and both u64 inputs after the call.  Exit 0 = all equal.
Recorded dumps are camera data and stay local; nothing of the vendor module is stored here.
"""
import os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import *
REC = 14720
OFF = dict(a2=(64, 8), a3=(72, 8), info=(80, 16), par=(96, 2320), st=(2416, 9752), c2=(12168, 452), cache=(12620, 1672), scm=(14292, 424))
def recs(path):
    b = open(path, 'rb').read(); out = []
    for i in range(len(b) // REC // 2):
        pre, post = b[(2 * i) * REC:(2 * i + 1) * REC], b[(2 * i + 1) * REC:(2 * i + 2) * REC]
        out.append((pre, post))
    return out
def hdr(r): return struct.unpack('<16I', r[:64])
def blk(r, k): o, n = OFF[k]; return r[o:o + n]
def u16(b, o): return struct.unpack_from('<H', b, o)[0]
def u32(b, o): return struct.unpack_from('<I', b, o)[0]
LOW = 0x20000000
LAY = dict(par=0x20000000, st=0x20001000, c2=0x20004000, cache=0x20005000, info=0x20006000, a2=0x20006100, a3=0x20006108)
SCM_FN = {332: 'sensor_alloc_analog_gain', 336: 'sensor_alloc_analog_gain_short', 340: 'sensor_alloc_digital_gain',
          348: 'sensor_alloc_integration_time', 352: 'sensor_alloc_integration_time_short', 356: 'sensor_set_integration_time',
          360: 'sensor_set_integration_time_short', 364: 'sensor_start_changes', 368: 'sensor_end_changes',
          372: 'sensor_set_analog_gain', 376: 'sensor_set_analog_gain_short', 380: 'sensor_set_digital_gain'}
def reloc_map(h):
    # original kernel address ranges -> low layout
    return [(h[10], 2320, LAY['par']), (h[11], 9752, LAY['st']), (h[12], 452, LAY['c2']), (h[14], 1672, LAY['cache'])]
def relocate_words(b, rm, log, name):
    b = bytearray(b)
    for o in range(0, len(b) - 3, 4):
        w = struct.unpack_from('<I', b, o)[0]
        for a, n, la in rm:
            if a and a <= w < a + n:
                struct.pack_into('<I', b, o, la + (w - a)); log.append((name, o, w)); break
        else:
            if 0x80000000 <= w < 0xc0000000 and name != 'scm': log.append((name, o, w, 'kptr'))
    return bytes(b)
def inputs(pre):
    h = hdr(pre); rm = reloc_map(h); log = []
    blocks = {k: relocate_words(blk(pre, k), rm, log, k) for k in ('par', 'st', 'c2', 'cache', 'a2', 'a3')}
    info = struct.pack('<4I', LAY['par'], LAY['st'], LAY['c2'], 0)
    return h, blocks, info, log
class Vend:
    def __init__(self, ko):
        def _div64(em):
            x = em.get_reg(UC_MIPS_REG_A0) | em.get_reg(UC_MIPS_REG_A1) << 32; y = em.get_reg(UC_MIPS_REG_A2) | em.get_reg(UC_MIPS_REG_A3) << 32
            q = x // y if y else 0; return (q & 0xffffffff, q >> 32)
        self.e = e = KoEmu(ko, max_insns=3_000_000, hle={"div64_u64": _div64})
        e.uc.mem_map(LOW, 0x10000)
        self.calls = []
        names = set(SCM_FN.values())
        self.fn_at = {e.addr(n): n for n in names if n in e.symaddr}
        def hk(uc, addr, size, ud):
            n = self.fn_at.get(addr)
            if n: self.calls.append((n, e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1)))
        for a in self.fn_at: e.uc.hook_add(UC_HOOK_CODE, hk, begin=a, end=a)
    def run(self, pre, scm_raw=None):
        e = self.e; h, blocks, info, log = inputs(pre)
        e.write(LOW, b'\0' * 0x10000)
        for k, v in blocks.items(): e.write(LAY[k], v)
        e.write(LAY['info'], info)
        ch = h[3]
        e.write(e.addr('ae_info') + 4 * ch, struct.pack('<I', LAY['info']))
        e.write(e.addr('ae_cache') + 4 * ch, struct.pack('<I', LAY['cache']))
        scm = bytearray(blk(pre, 'scm'))
        for o, n in SCM_FN.items(): struct.pack_into('<I', scm, o, e.addr(n))
        e.write(e.addr('sensor_ctrl_main'), bytes(scm))
        self.calls = []
        r = e.call('tisp_ae_tune', ch, h[4], LAY['a2'], LAY['a3'])
        out = {k: e.read(LAY[k], len(blocks[k])) for k in blocks}
        out['scm'] = e.read(e.addr('sensor_ctrl_main'), 424)
        return r, out, list(self.calls), log
def cmp(out, post, keys=('st', 'par', 'cache', 'c2', 'a2', 'a3')):
    h, cam, _, _ = inputs(post); d = []
    for k in keys:
        a, b = out[k], cam[k]
        for o in range(0, len(a), 4):
            if a[o:o+4] != b[o:o+4]: d.append((k, o, struct.unpack_from('<I', a, o)[0], struct.unpack_from('<I', b, o)[0]))
    return d
if __name__ == '__main__':
    if len(sys.argv) < 3: sys.exit(__doc__)
    vd = Vend(sys.argv[1]); n = bad = 0
    for path in sys.argv[2:]:
        for pre, post in recs(path):
            if hdr(pre)[0] != 0x39353241 or hdr(post)[0] != 0x39353241: continue
            r, out, calls, log = vd.run(pre); n += 1
            d = cmp(out, post)
            if r.stop or d:
                bad += 1
                if bad <= 10: print("%s seq %d: stop=%s %d words differ: %s" % (os.path.basename(path), hdr(pre)[1], r.stop, len(d),
                                    ' '.join('%s+%d stock %#x ours %#x' % x for x in d[:6])))
    print("oracle_t41_ae_tune: %d records, %d differ" % (n, bad))
    sys.exit(1 if bad or not n else 0)
