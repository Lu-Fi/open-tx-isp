#!/usr/bin/env python3
"""t32_fsfmt_2173_oracle.py OEM.ko HEADER_DIR [--n N] [--seed S]   (openimp #2173)

Runs the vendor ispcore_pad_event_handle (tx-isp-t32.ko 0xb8670, private block at subdev +0x118, bypass flag core +0x47c / tx-isp-t33.ko 0xff7ac, +0x114, +0x478) in Unicorn for the format events 0x3000001
(get) and 0x3000002 (set) on random channel states and compares with t32_fsfmt_get / t32_fsfmt_set of
driver/t32/tx_isp_t32_fsfmt.h (built for the host, ctypes): the 116-byte event block and the stored channel format
(vendor fc + 0).  Documented difference (BEYOND_VENDOR): on a found pixel format the vendor writes the kernel address of
the isp_output_fmt entry to block +32; checked to be that address, ours must keep the caller's word.
Exit 0 all equal, 1 mismatch, 2 setup error.  Vendor modules are never stored here: point it at your own copy."""
import argparse, ctypes, os, random, struct, subprocess, sys, tempfile
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools', 'ko_emu'))
from ko_emu import KoEmu

ap = argparse.ArgumentParser()
ap.add_argument('ko'); ap.add_argument('hdr'); ap.add_argument('--n', type=int, default=3000); ap.add_argument('--seed', type=int, default=2173)
a = ap.parse_args()
tmp = tempfile.mkdtemp(prefix='fsfmt2173.')
src = os.path.join(tmp, 'w.c'); so = os.path.join(tmp, 'w.so')
open(src, 'w').write('#include <string.h>\ntypedef unsigned int u32; typedef unsigned char u8;\n#include "tx_isp_t32_fsfmt.h"\n'
                     'void get(const u8 *s, u32 b, u8 *d) { t32_fsfmt_get(s, b, d); }\nint set(u8 *s, u8 *d) { return t32_fsfmt_set(s, d); }\n')
if subprocess.call([os.environ.get('CC', 'cc'), '-O1', '-shared', '-fPIC', '-Werror', '-Wall', '-I', a.hdr, src, '-o', so]):
    sys.exit(2)
lib = ctypes.CDLL(so)

calls = []
def h_ret0(e): return 0
def h_attr(e): calls.append('attr'); return 0
emu = KoEmu(a.ko, hle={'isp_printf': h_ret0, 'printk': h_ret0, '__init_waitqueue_head': h_ret0, 'private_init_completion': h_ret0, 'lib_tisp_msca_channel_attr_set': h_attr})
for n in ('isp_printf', 'private_init_completion', 'lib_tisp_msca_channel_attr_set'):   # defined in the module: trap them
    if n in emu.symaddr:
        emu.stubname[emu.addr(n)] = n
FN = emu.addr('ispcore_pad_event_handle'); TAB = emu.addr('isp_output_fmt')
tab = emu.read(TAB, 8 * 44)
bpp = [struct.unpack_from('<I', tab, i * 44 + 36)[0] for i in range(8)]
pixs = [struct.unpack_from('<I', tab, i * 44 + 32)[0] for i in range(8)]
if pixs != list(range(8)) or bpp != [12, 12, 16, 16, 16, 16, 8, 16]:
    print('fsfmt_2173: unexpected isp_output_fmt', pixs, bpp); sys.exit(2)
rnd = random.Random(a.seed)
fails = 0
def u32(b, o): return struct.unpack_from('<I', b, o)[0]
for it in range(a.n):
    emu.heap_reset()
    pad = emu.alloc(0x40); sd = emu.alloc(0x200); priv = emu.alloc(0x400); fc = emu.alloc(0x200); core = emu.alloc(0x500); data = emu.alloc(0x80)
    emu.write(pad, bytes(0x40)); emu.write(pad + 5, b'\x01')
    emu.write(pad, struct.pack('<I', sd)); emu.write(pad + 32, struct.pack('<I', fc))
    emu.write(sd + 0x114, struct.pack('<II', priv, priv)); emu.write(priv, bytes(rnd.getrandbits(8) for _ in range(0x400)))
    store = bytearray(rnd.getrandbits(8) for _ in range(116))
    blk = bytearray(rnd.getrandbits(8) for _ in range(116))
    k = rnd.random()
    pix = rnd.randrange(8) if k < .6 else rnd.choice([8, 9, 10, 0x3231564e, 0xffffffff, rnd.getrandbits(32)])
    struct.pack_into('<I', blk, 12, pix)
    if rnd.random() < .3:
        struct.pack_into('<II', blk, 4, rnd.choice([0, 1, 1920, 2560, 0x7fffffff, 0xffffffff]), rnd.choice([0, 1, 1080, 0xffffffff]))
    byp = rnd.choice([0, 1, 1, 2, 0xffffffff, rnd.getrandbits(32)])
    emu.write(fc, bytes(store) + bytes(rnd.getrandbits(8) for _ in range(0x200 - 116)))
    emu.write(fc + 0x74, struct.pack('<I', rnd.randrange(3))); emu.write(fc + 0x88, struct.pack('<I', core))
    emu.write(core + 0x478, struct.pack('<II', byp, byp)); emu.write(data, bytes(blk) + bytes(12))
    ev = rnd.choice([0x3000001, 0x3000002])
    calls.clear()
    r = emu.call(FN, pad, ev, data)
    if r.stop or (r.v0 & 0xffffffff) != 0:
        print('fsfmt_2173: vendor run', hex(ev), r.stop, hex(r.v0)); fails += 1; continue
    v_blk = bytearray(emu.read(data, 116)); v_store = bytearray(emu.read(fc, 116))
    o_store = (ctypes.c_ubyte * 116)(*store); o_blk = (ctypes.c_ubyte * 116)(*blk)
    if ev == 0x3000001:
        lib.get(o_store, ctypes.c_uint(byp), o_blk)
    else:
        found = lib.set(o_store, o_blk) == 0
        if found != (pix < 8):
            print('fsfmt_2173: found flag', pix, found); fails += 1
        if pix < 8:
            if u32(v_blk, 32) != TAB + 44 * pix:
                print('fsfmt_2173: vendor +32 not the table entry', hex(u32(v_blk, 32))); fails += 1
            if u32(bytes(o_blk), 32) != u32(blk, 32):
                print('fsfmt_2173: ours changed +32'); fails += 1
            v_blk[32:36] = bytes(o_blk)[32:36]; v_store[32:36] = bytes(o_store)[32:36]
    if bytes(v_blk) != bytes(o_blk) or bytes(v_store) != bytes(o_store):
        fails += 1
        if fails <= 5:
            d = [i for i in range(116) if v_blk[i] != o_blk[i] or v_store[i] != o_store[i]]
            print('fsfmt_2173: DIFF ev %x pix %#x byp %#x bytes %s' % (ev, pix, byp, d[:12]))
print('fsfmt_2173 %s: %d states, %d fails' % (os.path.basename(a.ko), a.n, fails))
sys.exit(1 if fails else 0)
