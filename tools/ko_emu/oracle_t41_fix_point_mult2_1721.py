#!/usr/bin/env python3
"""oracle_t41_fix_point_mult2_1721.py STOCK_T41_KO MATH_C [--obj OURS_O] [--mutant MUT_C].. [--n 200] [--seed 1721]

openimp #1721: T41 fix_point_mult2_32 (stock tx-isp-t41.ko 10534b89 0x17d84) and fix_point_mult3_32 (0x17dc8 =
mult2(p, mult2(p, a, b), c)) against ours (driver/t41/tx_isp_t41_math.c).  The stock functions run in Unicorn
(ko_emu); ours are cut out of MATH_C and built for the host (u32 arithmetic, the same wrap as MIPS), and with --obj
also run from a mipsel object that contains them (T41_NOINL_O).  Inputs per p: edge operands, full-range random
pairs, small (Q16) pairs and the tisp_ae_fps_calc_max_exp shape (first = lines << p); mult3: random triples.
p = 0..31 plus 32, 33, 63, -1, -17, 0x80000000 (stock uses p mod 32 and has no range test).  Compared: $v0.
Exit 0 = all equal.  Nothing of the vendor module is stored here."""
import argparse, os, random, re, subprocess, sys, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn.mips_const import UC_MIPS_REG_V0
M32 = 0xffffffff
FN = {2: "fix_point_mult2_32", 3: "fix_point_mult3_32"}


def host_fn(src):
    s = open(src).read()
    body = ""
    for pat in (r'\ns32 fix_point_mult2_32\(s32 point_pos, s32 first, s32 second\)\n\{.*?\n\}\n',
                r'\nu32 fix_point_mult3_32\(u32 point_pos, u32 first, u32 second, u32 third\)\n\{.*?\n\}\n'):
        m = re.search(pat, s, re.S)
        if not m:
            sys.exit("oracle_t41_fix_point_mult2_1721: %s not found in %s" % (pat[2:40], src))
        body += m.group(0)
    hdr = os.path.join(os.path.dirname(os.path.abspath(src)), "..", "include", "tx_isp", "tx_isp_math.h")
    inc = '#include "%s"\n' % os.path.abspath(hdr) if os.path.exists(hdr) and "tx_isp_fix" in body else ""
    d = tempfile.mkdtemp()
    c, x = os.path.join(d, "m.c"), os.path.join(d, "m")
    open(c, "w").write('#include <stdio.h>\n#include <stdint.h>\ntypedef uint32_t u32; typedef int32_t s32;\n'
                       'typedef uint64_t u64; typedef int64_t s64;\n' + inc + body +
                       'int main(void){unsigned f,p,a,b,c; while(scanf("%u %u %u %u %u",&f,&p,&a,&b,&c)==5)'
                       ' printf("%u\\n", f == 2 ? (u32)fix_point_mult2_32((s32)p,(s32)a,(s32)b) : fix_point_mult3_32(p,a,b,c));'
                       ' return 0;}\n')
    subprocess.run([os.environ.get("CC", "cc"), "-O1", "-fwrapv", "-w", "-o", x, c], check=True)
    return d, x


def cases(n, seed):
    rnd = random.Random(seed)
    ps = list(range(32)) + [32, 33, 63, M32, (-17) & M32, 0x80000000]
    out = []
    for p in ps:
        sh = p & 31
        edges = [0, 1, 3, 0x7fffffff, 0x80000000, M32, (1 << sh) & M32, ((1 << sh) - 1) & M32, 0x10000]
        out += [(2, p, a, b, 0) for a in edges for b in edges]
        out += [(2, p, rnd.getrandbits(32), rnd.getrandbits(32), 0) for _ in range(n)]
        out += [(2, p, rnd.getrandbits(16), rnd.getrandbits(16), 0) for _ in range(n // 4)]
        out += [(2, p, (rnd.getrandbits(16) << sh) & M32, rnd.getrandbits(rnd.choice((8, 12, 16, 20))), 0) for _ in range(n // 4)]
        out += [(3, p, rnd.getrandbits(32), rnd.getrandbits(32), rnd.getrandbits(32)) for _ in range(n // 4)]
        out += [(3, p, rnd.getrandbits(16), rnd.getrandbits(16), rnd.getrandbits(16)) for _ in range(n // 8)]
    return out


def emu(e, cs, who):
    r = []
    for f, p, x, y, z in cs:
        e.call(FN[f], p, x, y, z)
        if e.stop:
            sys.exit("oracle_t41_fix_point_mult2_1721: %s run of %s stopped: %s" % (who, FN[f], e.stop))
        r.append(e.get_reg(UC_MIPS_REG_V0) & M32)
    return r


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("ko"); ap.add_argument("math_c"); ap.add_argument("--obj")
    ap.add_argument("--mutant", action="append", default=[], help="mutant MATH_C that must deviate (repeatable)")
    ap.add_argument("--n", type=int, default=200); ap.add_argument("--seed", type=int, default=1721)
    a = ap.parse_args()
    cs = cases(a.n, a.seed)
    want = emu(KoEmu(a.ko), cs, "stock")
    d, exe = host_fn(a.math_c)
    r = subprocess.run([exe], input="".join("%u %u %u %u %u\n" % c for c in cs), capture_output=True, text=True, check=True)
    subprocess.run(["rm", "-rf", d])
    sides = [("host", [int(t) for t in r.stdout.split()])]
    if a.obj:
        sides.append(("obj", emu(KoEmu(a.obj), cs, "ours")))
    bad = 0
    for name, g in sides:
        diff = [(c, w, x) for c, w, x in zip(cs, want, g) if w != x]
        bad += len(diff) + (len(g) != len(want))
        for (f, p, x, y, z), w, gg in diff[:5]:
            print("DEVIATION %s %s p=%#x a=%#x b=%#x c=%#x stock=%#x ours=%#x" % (name, FN[f], p, x, y, z, w, gg))
        if diff:
            print("  %s: %d deviations, p values: %s" % (name, len(diff), sorted({c[1] for c, _, _ in diff})[:40]))
    print("oracle_t41_fix_point_mult2_1721: %s (%d cases x %d sides, %d deviations)" % ("ok" if not bad else "FAIL", len(cs), len(sides), bad))
    alive = 0
    for mf in a.mutant:                             # mutant sources: each one must deviate somewhere (stock run reused)
        d, exe = host_fn(mf)
        r = subprocess.run([exe], input="".join("%u %u %u %u %u\n" % c for c in cs), capture_output=True, text=True, check=True)
        subprocess.run(["rm", "-rf", d])
        n = sum(1 for w, x in zip(want, [int(t) for t in r.stdout.split()]) if w != x)
        print("  mutant %s: %s (%d deviations)" % (os.path.basename(mf), "killed" if n else "ALIVE", n))
        alive += not n
    sys.exit(1 if bad or alive else 0)


if __name__ == "__main__":
    main()
