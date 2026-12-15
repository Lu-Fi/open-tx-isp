#!/usr/bin/env python3
"""mxu2_uc.py - XBurst MXU2 (128-bit SIMD) for the Unicorn MIPS32 emulation of ko_emu.py.

Unicorn has no MXU2.  Mxu2(emu) hooks every instruction of a KoEmu: a word that is an MXU2 instruction is run on
a lane model here (32 vector registers of 16 bytes) and skipped; a MIPS branch whose delay slot is an MXU2
instruction is evaluated here too (condition, delay slot, target), since the delay slot cannot be skipped on its own.

Encodings and semantics follow the Ingenic XBurst MXU2 programming manual (section 3; the rows below are its
encoding tables) and tests/t32_oracle/mxu2/t32_mxu2.h, the C lane model that tests/t32_oracle/mxu2 checks against
the vendor module's own use: the 10-bit LU1Q / SU1Q offset is added unscaled (binutils 2.45 encodes it so), SHUFV
selector bit 7 gives 0, OR1Q is ORV.  An MXU2-looking word outside these rows stops the emulation with an error
instead of guessing.

    from mxu2_uc import Mxu2
    mx = Mxu2(emu)          # emu: KoEmu;  mx.n = MXU2 instructions run, mx.ops = Counter per mnemonic
"""
import collections, struct
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_0, UC_MIPS_REG_PC

# manual rows: bit fields from bit 31 down (literal bits or a field name), then the syntax name per fmt (or one name)
ROWS = """
010010 10000 vrt:5 vrs:5 vrd:5 1010 fmt:2 | CEQ
010010 10000 vrt:5 vrs:5 vrd:5 1011 fmt:2 | CNE
010010 10000 vrt:5 vrs:5 vrd:5 1100 fmt:2 | CLTS
010010 10000 vrt:5 vrs:5 vrd:5 1101 fmt:2 | CLTU
010010 10000 vrt:5 vrs:5 vrd:5 1110 fmt:2 | CLES
010010 10000 vrt:5 vrs:5 vrd:5 1111 fmt:2 | CLEU
010010 10000 vrt:5 vrs:5 vrd:5 0010 fmt:2 | MAXS
010010 10000 vrt:5 vrs:5 vrd:5 0011 fmt:2 | MINS
010010 10000 vrt:5 vrs:5 vrd:5 0100 fmt:2 | MAXU
010010 10000 vrt:5 vrs:5 vrd:5 0101 fmt:2 | MINU
010010 10000 vrt:5 vrs:5 vrd:5 0110 fmt:2 | SRA
010010 10000 vrt:5 vrs:5 vrd:5 0111 fmt:2 | SRL
010010 10000 vrt:5 vrs:5 vrd:5 1000 fmt:2 | SRAR
010010 10000 vrt:5 vrs:5 vrd:5 1001 fmt:2 | SRLR
010010 10001 vrt:5 vrs:5 vrd:5 0001 fmt:2 | SUBSA
010010 10001 vrt:5 vrs:5 vrd:5 0011 fmt:2 | SUBUA
010010 10001 vrt:5 vrs:5 vrd:5 0100 fmt:2 | ADDSS
010010 10001 vrt:5 vrs:5 vrd:5 0101 fmt:2 | SUBSS
010010 10001 vrt:5 vrs:5 vrd:5 0110 fmt:2 | ADDUU
010010 10001 vrt:5 vrs:5 vrd:5 0111 fmt:2 | SUBUU
010010 10001 vrt:5 vrs:5 vrd:5 1000 fmt:2 | ADD
010010 10001 vrt:5 vrs:5 vrd:5 1010 fmt:2 | SLL
010010 10001 vrt:5 vrs:5 vrd:5 1011 fmt:2 | SUB
010010 10010 vrt:5 vrs:5 vrd:5 0001 fmt:2 | MUL
010010 10010 vrt:5 vrs:5 vrd:5 0010 fmt:2 | DIVU
010010 10010 vrt:5 vrs:5 vrd:5 0011 fmt:2 | MADD
010010 10010 vrt:5 vrs:5 vrd:5 0101 fmt:2 | MSUB
010010 10110 vrt:5 vrs:5 vrd:5 111000 | ANDV
010010 10110 vrt:5 vrs:5 vrd:5 111001 | NORV
010010 10110 vrt:5 vrs:5 vrd:5 111010 | ORV
010010 10110 vrt:5 vrs:5 vrd:5 111011 | XORV
010010 11110 00000 vrs:5 vrd:5 0000 fmt:2 | CEQZ
010010 11110 00000 vrs:5 vrd:5 0001 fmt:2 | CNEZ
010010 11110 00000 vrs:5 vrd:5 0010 fmt:2 | CLTZ
010010 11110 00000 rs:5 vrd:5 1111 fmt:2 | MFCPU
011100 vrr:5 vrt:5 vrs:5 vrd:5 011000 | SHUFV
011100 vrr:5 vrt:5 vrs:5 vrd:5 011001 | BSELV
011100 fmt:2 10 imm:6 vrs:5 vrd:5 111000 | SLLI
011100 fmt:2 00 imm:6 vrs:5 vrd:5 111001 | SRAI
011100 fmt:2 01 imm:6 vrs:5 vrd:5 111001 | SRARI
011100 fmt:2 10 imm:6 vrs:5 vrd:5 111001 | SRLI
011100 fmt:2 11 imm:6 vrs:5 vrd:5 111001 | SRLRI
011100 fmt:2 imm:8 vrs:5 vrd:5 110010 | INSFMXU
011100 fmt:2 imm:8 vrs:5 vrd:5 110101 | REPI
011100 fmt:2 imm:8 rd:5 vrs:5 110011 | MTCPUS
011100 fmt:2 imm:8 rd:5 vrs:5 110100 | MTCPUU
011100 base:5 offset:10 vrd:5 010100 | LU1Q
011100 base:5 offset:10 vrd:5 101100 | LU1Q
011100 base:5 offset:10 vrd:5 011100 | SU1Q
011100 base:5 offset:10 vrd:5 111100 | SU1Q
011100 base:5 index:5 00000 vrd:5 000111 | LU1QX
011100 base:5 index:5 10000 vrd:5 000111 | LU1QX
011100 base:5 index:5 00100 vrd:5 000111 | SU1QX
011100 base:5 index:5 10100 vrd:5 000111 | SU1QX
011100 imm:15 vrd:5 0011 fmt:2 | LI
"""
# LA1Q / SA1Q / LA1QX / SA1QX (aligned forms) are run as the unaligned ones.


def _table():
    tab = []
    for line in ROWS.strip().split("\n"):
        pat, name = [x.strip() for x in line.split("|")]
        pos, mask, match, fields = 32, 0, 0, {}
        for t in pat.split():
            if ":" in t:
                f, w = t.split(":"); w = int(w); pos -= w; fields[f] = (pos, w)
            else:
                w = len(t); pos -= w; mask |= ((1 << w) - 1) << pos; match |= int(t, 2) << pos
        assert pos == 0, line
        tab.append((mask, match, fields, name))
    return tab


TAB = _table()
FMT = {1: "B", 2: "H", 4: "I", 8: "Q"}


def decode(w):
    """(name, fields, element bytes) of an MXU2 word, None for anything else"""
    op = w >> 26
    if op != 0x12 and op != 0x1c:
        return None
    hit = [(n, {k: (w >> p) & ((1 << wd) - 1) for k, (p, wd) in f.items()}) for m, v, f, n in TAB if w & m == v]
    if len(hit) != 1:
        return None
    n, f = hit[0]
    return n, f, 1 << f.get("fmt", 0)


def looks_mxu2(w):
    """COP2 words, and the SPECIAL2 function codes no MIPS32r2 instruction uses"""
    op, fn = w >> 26, w & 0x3f
    return op == 0x12 or (op == 0x1c and fn not in (0, 1, 2, 4, 5, 0x20, 0x21, 0x3f))


def _sx(x, es):
    b = 8 * es
    return x - (1 << b) if x >> (b - 1) else x


def _ld(v, es): return list(struct.unpack("<%d%s" % (16 // es, FMT[es]), v))
def _st(l, es):
    m = (1 << (8 * es)) - 1
    return struct.pack("<%d%s" % (16 // es, FMT[es]), *[x & m for x in l])


def _sat_s(x, es):
    hi = (1 << (8 * es - 1)) - 1
    return max(-hi - 1, min(hi, x))


def _sat_u(x, es): return max(0, min((1 << (8 * es)) - 1, x))


def _op3(name, es, d, x, y):
    b = 8 * es; m = (1 << b) - 1; sh = y & (b - 1); sx, sy = _sx(x, es), _sx(y, es)
    if name == "ADD": return x + y
    if name == "SUB": return x - y
    if name == "MUL": return x * y
    if name == "MADD": return d + x * y
    if name == "MSUB": return d - x * y
    if name == "DIVU": return x // y if y else m
    if name == "ADDSS": return _sat_s(sx + sy, es)
    if name == "ADDUU": return _sat_u(x + y, es)
    if name == "SUBSS": return _sat_s(sx - sy, es)
    if name == "SUBUU": return _sat_u(x - y, es)
    if name == "SUBSA": return abs(sx - sy)
    if name == "SUBUA": return abs(x - y)
    if name == "CEQ": return m if x == y else 0
    if name == "CNE": return m if x != y else 0
    if name == "CLTS": return m if sx < sy else 0
    if name == "CLTU": return m if x < y else 0
    if name == "CLES": return m if sx <= sy else 0
    if name == "CLEU": return m if x <= y else 0
    if name == "MAXS": return max(sx, sy)
    if name == "MINS": return min(sx, sy)
    if name == "MAXU": return max(x, y)
    if name == "MINU": return min(x, y)
    if name == "SLL": return x << sh
    if name == "SRA": return sx >> sh
    if name == "SRL": return x >> sh
    if name == "SRAR": return (sx >> sh) + (((x >> (sh - 1)) & 1) if sh else 0)
    if name == "SRLR": return (x >> sh) + (((x >> (sh - 1)) & 1) if sh else 0)
    raise KeyError(name)


OP3 = ("ADD SUB MUL MADD MSUB DIVU ADDSS ADDUU SUBSS SUBUU SUBSA SUBUA CEQ CNE CLTS CLTU CLES CLEU MAXS MINS MAXU MINU "
       "SLL SRA SRL SRAR SRLR").split()
SHI = {"SLLI": "SLL", "SRAI": "SRA", "SRLI": "SRL", "SRARI": "SRAR", "SRLRI": "SRLR"}
BRANCH = {4: "beq", 5: "bne", 6: "blez", 7: "bgtz", 0x14: "beql", 0x15: "bnel", 0x16: "blezl", 0x17: "bgtzl"}


class Mxu2:
    def __init__(self, emu):
        self.e = emu; self.vr = [bytes(16)] * 32
        self.n = 0; self.ops = collections.Counter(); self.err = None
        self._c = {}
        emu.uc.hook_add(UC_HOOK_CODE, self._hook)

    def reset(self):
        self.vr = [bytes(16)] * 32

    def g(self, r): return self.e.uc.reg_read(UC_MIPS_REG_0 + r) & 0xffffffff
    def gs(self, r, v):
        if r:
            self.e.uc.reg_write(UC_MIPS_REG_0 + r, v & 0xffffffff)

    def _classify(self, addr):
        w, w2 = struct.unpack("<II", self.e.uc.mem_read(addr, 8))
        d = decode(w)
        if d:
            return ("mx", d)
        if looks_mxu2(w):
            return ("bad", w)
        op = w >> 26; d2 = decode(w2)
        if d2 is None:
            return ("bad2", w2) if looks_mxu2(w2) and self._is_branch(w) else None
        if op in BRANCH or (op == 1 and ((w >> 16) & 0x1f) in (0, 1, 2, 3)):
            return ("br", w, d2)
        if self._is_branch(w):
            return ("bad", w)
        return None

    @staticmethod
    def _is_branch(w):
        op, fn = w >> 26, w & 0x3f
        return op in BRANCH or op in (1, 2, 3) or (op == 0 and fn in (8, 9))

    def _hook(self, uc, addr, size, ud):
        c = self._c.get(addr, 0)
        if c == 0:
            c = self._c[addr] = self._classify(addr)
        if c is None:
            return
        if c[0] == "mx":
            self.run(*c[1])
            uc.reg_write(UC_MIPS_REG_PC, addr + 4)
        elif c[0] == "br":
            w = c[1]; op = w >> 26; rs, rt = self.g((w >> 21) & 31), self.g((w >> 16) & 31)
            off = _sx(w & 0xffff, 2) * 4; likely = False
            if op == 1:
                k = (w >> 16) & 0x1f; likely = k in (2, 3)
                taken = (_sx(rs, 4) < 0) if k in (0, 2) else (_sx(rs, 4) >= 0)
            else:
                nm = BRANCH[op]; likely = nm.endswith("l") and nm not in ("bgtz",)
                likely = op >= 0x14
                base = nm[:-1] if op >= 0x14 else nm
                taken = {"beq": rs == rt, "bne": rs != rt, "blez": _sx(rs, 4) <= 0, "bgtz": _sx(rs, 4) > 0}[base]
            if taken or not likely:
                self.run(*c[2])
            self.e.insns += 1
            uc.reg_write(UC_MIPS_REG_PC, addr + 4 + off if taken else addr + 8)
        else:
            self.err = "MXU2: no model for word %#010x at %s (%s)" % (c[1], self.e.where(addr), c[0])
            self.e.stop = self.err
            uc.emu_stop()

    def run(self, name, f, es):
        vr = self.vr; self.n += 1; self.ops[name + ("" if "fmt" not in f else "BHWD"[f["fmt"]])] += 1
        if name in OP3 or name in SHI:
            a = _ld(vr[f["vrs"]], es); d = _ld(vr[f["vrd"]], es)
            if name in SHI:
                b = [f["imm"]] * len(a); name = SHI[name]
            else:
                b = _ld(vr[f["vrt"]], es)
            vr[f["vrd"]] = _st([_op3(name, es, d[i], a[i], b[i]) for i in range(len(a))], es)
        elif name in ("ANDV", "ORV", "XORV", "NORV"):
            a = int.from_bytes(vr[f["vrs"]], "little"); b = int.from_bytes(vr[f["vrt"]], "little")
            r = {"ANDV": a & b, "ORV": a | b, "XORV": a ^ b, "NORV": ~(a | b)}[name] & ((1 << 128) - 1)
            vr[f["vrd"]] = r.to_bytes(16, "little")
        elif name == "BSELV":       # vrd = vrr ? vrt : vrs, bitwise
            s = int.from_bytes(vr[f["vrs"]], "little"); t = int.from_bytes(vr[f["vrt"]], "little")
            r = int.from_bytes(vr[f["vrr"]], "little")
            vr[f["vrd"]] = ((r & t) | (~r & s) & ((1 << 128) - 1)).to_bytes(16, "little")
        elif name == "SHUFV":       # pairs { vrt byte i, vrs byte i }, selected by the bytes of vrr
            s, t, sel = vr[f["vrs"]], vr[f["vrt"]], vr[f["vrr"]]
            src = bytes(x for i in range(16) for x in (t[i], s[i]))
            vr[f["vrd"]] = bytes(0 if k & 0x80 else src[k & 31] for k in sel)
        elif name in ("CEQZ", "CNEZ", "CLTZ"):
            a = _ld(vr[f["vrs"]], es); m = (1 << (8 * es)) - 1
            t = {"CEQZ": lambda x: x == 0, "CNEZ": lambda x: x != 0, "CLTZ": lambda x: _sx(x, es) < 0}[name]
            vr[f["vrd"]] = _st([m if t(x) else 0 for x in a], es)
        elif name == "MFCPU":
            vr[f["vrd"]] = _st([self.g(f["rs"])] * (16 // es), es)
        elif name in ("MTCPUS", "MTCPUU"):
            x = _ld(vr[f["vrs"]], es)[f["imm"] & (16 // es - 1)]
            self.gs(f["rd"], _sx(x, es) if name == "MTCPUS" else x)
        elif name == "REPI":
            a = _ld(vr[f["vrs"]], es)
            vr[f["vrd"]] = _st([a[f["imm"] & (16 // es - 1)]] * (16 // es), es)
        elif name == "INSFMXU":
            d = _ld(vr[f["vrd"]], es); d[f["imm"] & (16 // es - 1)] = _ld(vr[f["vrs"]], es)[0]
            vr[f["vrd"]] = _st(d, es)
        elif name == "LI":
            imm = f["imm"]
            v = imm & 0xff if es == 1 else _sx(imm & 0x7fff, 2) if not imm & 0x4000 else _sx((imm & 0x7fff) | 0x8000, 2)
            vr[f["vrd"]] = _st([v] * (16 // es), es)
        elif name in ("LU1Q", "SU1Q", "LU1QX", "SU1QX"):
            if name.endswith("X"):
                a = (self.g(f["base"]) + self.g(f["index"])) & 0xffffffff
            else:
                o = f["offset"]; o = o - 0x400 if o & 0x200 else o
                a = (self.g(f["base"]) + o) & 0xffffffff
            if name[0] == "L":
                vr[f["vrd"]] = self.e.read(a, 16)
            else:
                self.e.write(a, vr[f["vrd"]])
        else:
            raise KeyError(name)
