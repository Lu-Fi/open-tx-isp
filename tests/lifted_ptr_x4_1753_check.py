#!/usr/bin/env python3
"""Lifted-driver x4 pointer slip scanner, all owned SoCs (Lu-Fi/openimp#1753, class of T40 #1752).

The lifter keeps MIPS registers in locals named after the register (`uintptr_t *s0`, `uint32_t *v1`, `local_20`) and
writes the OEM byte arithmetic `addiu a0,s0,92` as C `s0 + 92`.  With a typed pointer C scales that by sizeof(*s0):
the address lands at s0 + 368.  Stores through it (or a list node / mutex address built from it) hit memory outside
the object (#1752: T40 tx_isp_vin_probe initialised the VIN mutex 888 bytes too far; #1753: T30 QBUF list node).

lifted_ptr_scale_check.py sees only whole statements `X = P + N;` and lifted_ptr_class_check.py's `inline` class only
scans T30, and both splitters miss functions whose signature spans several lines (frame_channel_unlocked_ioctl_raw).
This check closes that gap for the lifter-register form:

  x4   `P + N` / `P - N` (N a literal) anywhere in a statement, P a register-named local declared as a pointer to an
       element of size > 1, not cast to a byte / integer type first (`(char *)s0 + 92` and `(uintptr_t)s0 + 92` are
       byte-correct and not reported).  Whole `X = P + N;` / `P += N;` statements are left to lifted_ptr_scale_check.py
       on the files it scans (t23/t30/t40/t41) and reported here for t20/t21.

Files: the lifted sources of t20/t21/t23/t30/t40/t41 (t10 and t31 have no lifted register locals; driver/t32 and
driver/t33 are not ours).  Inactive code (`#if 0`, the non-Kbuild side, hand-written stub tails) is masked as in
lifted_ptr_scale_check.py.

Baseline (tests/lifted_ptr_x4_1753_baseline.txt): `<tag> <function> x4 <count> <status> [note]`, status as in
lifted_ptr_scale_check.py (open / unreach / dead / layout / shim / ok / fixed) plus `pending` (confirmed against the
vendor ko, the fix is on a branch in the merge queue; the entry disappears when it lands).  The check fails when a function is
missing from the baseline, its count grew, or a baselined entry is `open` (live and not yet compared with the vendor ko).

usage: lifted_ptr_x4_1753_check.py [--selftest] [--baseline FILE] [--write-baseline FILE] [--list]
"""
import os, re, subprocess, sys, argparse, collections

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import lifted_ptr_scale_check as psc

FILES = (("t20", "t20_fw/onefile.sh"), ("t21", "../driver/t21/tx_isp_t21_recovered.c"),
         ("t23", "../driver/t23/tx_isp_t23_core.c"), ("t30", "../driver/t30/tx_isp_t30_recovered.c"),
         ("t40", "../driver/t40/tx_isp_t40_recovered.c"), ("t41", "../driver/t41/tx_isp_t41_recovered.c"))
def path(rel):   # a script joins the units of one chip and prints the file
    p = os.path.join(HERE, rel)
    return subprocess.check_output([p], text=True).strip() if p.endswith(".sh") else p

STMT_COVERED = {"t23", "t30", "t40", "t41"}          # lifted_ptr_scale_check.py scans the whole-statement forms there
NUM = r"(0x[0-9a-fA-F]+|\d+)"
REG = re.compile(r"^(s[0-8]|v[01]|a[0-3]|t[0-9]|local_\w+|gp|fp|at|__p_\w+)$")
DECL = re.compile(r"\b(uintptr_t|uint32_t|int32_t|int|uint16_t|int16_t|int64_t|uint64_t|long|unsigned|u32|s32|u16|s16)"
                  r"\s*\*\s*(\w+)\s*[=;,)]")
USE = re.compile(r"(\(\s*[\w ]+\**\s*\)\s*)?(?<![\w.>*&])([A-Za-z_]\w*)\s*([+-])\s*" + NUM + r"\b(?!\s*[\*/])")
OKCAST = re.compile(r"char|uint8_t|\bu8\b|^\(\s*(uintptr_t|uint32_t|int32_t|int|long|unsigned|size_t|u32|s32)\s*\)")
SIG = re.compile(r"^[A-Za-z_][\w \*]*?[ \*](\w+)\(([^;{}]*)$")


def strip_comments(lines):
    out, inc = [], False
    for l in lines:
        s = l
        if inc:
            if "*/" not in s:
                out.append("")
                continue
            s, inc = s.split("*/", 1)[1], False
        s = re.sub(r"/\*.*?\*/", "", s)
        if "/*" in s:
            s, inc = s.split("/*", 1)[0], True
        out.append(re.sub(r"//.*$", "", s))
    return out


def join_signatures(lines):
    """A signature over several lines becomes one line (same line count, the rest blanked) so psc.FUNC matches."""
    out = list(lines)
    i = 0
    while i < len(out):
        if SIG.match(out[i]) and ")" not in out[i]:
            j, acc = i + 1, out[i]
            while j < len(out) and j < i + 10:
                acc += " " + out[j].strip()
                if ")" in out[j]:
                    break
                j += 1
            if j + 1 < len(out) and out[j + 1] == "{" and psc.FUNC.match(acc):
                for k in range(i, j):
                    out[k] = ""
                out[j] = acc
                i = j
        i += 1
    return out


def cut_stub_tails_multiline(lines):
    """psc.cut_stub_tails with a `return` that wraps over several lines as the last statement of the
    `#ifdef REGTRACE_KERNEL_TREE_BUILD { ... }` block (T41 tisp_dpc_gain_interp): the lifted tail behind it is blanked."""
    out = list(lines)
    i = 0
    while i < len(out):
        if psc.FUNC.match(out[i]) and i + 2 < len(out) and out[i + 1] == "{" \
                and re.match(r"\s*#\s*ifdef\s+REGTRACE_KERNEL_TREE_BUILD\b", out[i + 2]):
            j = i + 1
            while j < len(out) and out[j] != "}":
                j += 1
            e, d, has_else = i + 3, 1, False
            while e < j and d:
                if re.match(r"\s*#\s*(if|ifdef|ifndef)\b", out[e]):
                    d += 1
                elif re.match(r"\s*#\s*(else|elif)\b", out[e]) and d == 1:
                    has_else = True
                elif re.match(r"\s*#\s*endif\b", out[e]):
                    d -= 1
                e += 1
            blk = [l for l in out[i + 3:e - 1] if l.strip()]
            if not has_else and len(blk) >= 3 and blk[0] == "    {" and blk[-1] == "    }":
                r = len(blk) - 2
                while r > 0 and not re.match(r"^\s{8}return\b", blk[r]) and len(blk[r]) - len(blk[r].lstrip()) > 8:
                    r -= 1
                if re.match(r"^\s{8}return\b", blk[r]) and blk[-2].rstrip().endswith(";"):
                    for q in range(e, j):
                        out[q] = ""
            i = j
        i += 1
    return out


def prep(lines):
    l = cut_stub_tails_multiline(join_signatures(strip_comments(lines)))
    return psc.cut_hard_returns(psc.mask_inactive(psc.cut_hard_returns(psc.cut_stub_tails(l))))


def scan(lines, tag):
    hits = collections.defaultdict(list)
    for name, ln, body in psc.functions(prep(lines)):
        typed = {}
        for l in body[1:]:
            for m in DECL.finditer(l):
                if REG.match(m.group(2)):
                    typed[m.group(2)] = m.group(1)
        if not typed:
            continue
        for k, s in enumerate(body[1:], 1):
            if not s.strip():
                continue
            if tag in STMT_COVERED and (psc.RE_OFF.match(s) or psc.RE_ACC.match(s)):
                continue
            for m in USE.finditer(s):
                cast, idn = m.group(1), m.group(2)
                if idn not in typed:
                    continue
                if cast and OKCAST.search(cast.strip()):
                    continue
                hits[name].append((ln + k, s.strip()))
                break
    return hits


SELFTEST = r"""
static long fc_ioctl_raw(struct file *a0_file,
			 unsigned int a1,
			 unsigned long a2)
{
    uintptr_t *s0 = 0;
    uintptr_t s8 = 0;
    /* (s0 + 4) in a comment is not code */
    *(uint32_t *)((char *)s0 + 92) = (s0 + 92);
    *(uint32_t *)((char *)s0 + 96) = (uintptr_t)s0 + 92;
    *(uint32_t *)((char *)s8 + 532) = (s8 + 76);
    return 0;
}

int32_t vin_probe(uintptr_t a0)
{
    uintptr_t *s0 = 0;
    uint8_t *v0 = 0;
    private_raw_mutex_init(s0 + 296, 0, 0);
    memcpy((void *)(uintptr_t)(v0 + 8), 0, 4);
    memcpy((void *)((char *)s0 + 8), 0, 4);
    return 0;
}

int32_t dpc_interp(uint32_t a0, uint32_t a1)
{
#ifdef REGTRACE_KERNEL_TREE_BUILD
    {
        if (a0 > 1)
            return -EINVAL;
        return helper(a0,
            a1);
    }
#endif
    uint32_t *s2 = 0;
    interp(a0, a1, s2 + 798);
    return 0;
}
"""


def selftest():
    h = scan(SELFTEST.split("\n"), "t30")
    exp = {"fc_ioctl_raw": 1, "vin_probe": 1}
    got = {k: len(v) for k, v in h.items()}
    if got != exp:
        print("lifted_ptr_x4_1753_check: SELFTEST FAIL: %s (expected %s)" % (got, exp))
        return 1
    print("lifted_ptr_x4_1753_check: selftest ok")
    return 0


def live_sets():
    live = {}
    for tag, rel in FILES:
        p = path(rel)
        d = os.path.join(HERE, "../driver/t20") if tag == "t20" else os.path.dirname(p)
        oth = [os.path.join(d, f) for f in os.listdir(d) if f.rsplit(".", 1)[-1] in ("c", "h", "inc") and os.path.join(d, f) != p
               and not f.endswith("recovered.c")]
        oth += [os.path.join(HERE, "../driver/common", f) for f in os.listdir(os.path.join(HERE, "../driver/common"))
                if f.endswith((".c", ".h"))]
        live[tag] = psc.live_set(p, oth)[1]
    return live


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--selftest", action="store_true")
    ap.add_argument("--baseline")
    ap.add_argument("--write-baseline")
    ap.add_argument("--list", action="store_true")
    a = ap.parse_args()
    if a.selftest:
        return selftest()
    allres = {}
    for tag, rel in FILES:
        for fn, v in scan(open(path(rel), encoding="utf-8", errors="replace").read().split("\n"), tag).items():
            allres[(tag, fn, "x4")] = v
    if a.list:
        for (tag, fn, cl), v in sorted(allres.items()):
            for ln, t in v:
                print("%s %s:%d %s" % (tag, fn, ln, t[:140]))
        return 0
    if a.write_baseline:
        live = live_sets()
        old = {}
        if os.path.exists(a.write_baseline):
            for l in open(a.write_baseline):
                f = l.rstrip("\n").split(None, 5)
                if len(f) >= 5 and not l.startswith("#"):
                    old[tuple(f[:3])] = (f[4], f[5] if len(f) > 5 else "")
        with open(a.write_baseline, "w") as o:
            o.write("# lifted_ptr_x4_1753_check.py baseline: <tag> <function> x4 <count> <status> [note]\n")
            for key, v in sorted(allres.items()):
                st, note = old.get(key, ("", ""))
                if st in ("", "open", "unreach"):
                    st = "open" if key[1] in live[key[0]] else "unreach"
                o.write(("%s %s %s %d %s %s" % (key[0], key[1], key[2], len(v), st, note)).rstrip() + "\n")
        print("wrote %d entries" % len(allres))
        return 0
    base = {}
    for l in open(a.baseline):
        f = l.rstrip("\n").split(None, 5)
        if len(f) >= 5 and not l.startswith("#"):
            base[tuple(f[:3])] = (int(f[3]), f[4])
    bad = 0
    for key, v in sorted(allres.items()):
        if key not in base:
            print("FAIL: new x4 finding %s %s (%d): line %d %s" % (key[0], key[1], len(v), v[0][0], v[0][1][:120]))
            bad += 1
        elif len(v) > base[key][0]:
            print("FAIL: %s %s x4 grew %d -> %d: %s" % (key[0], key[1], base[key][0], len(v), v[-1][1][:120]))
            bad += 1
        elif base[key][1] == "open":
            print("FAIL: %s %s x4 is live and not compared with the vendor ko (status open)" % key[:2])
            bad += 1
    for key in sorted(set(base) - set(allres)):
        print("note: %s %s x4 gone (fixed / replaced): drop it from the baseline" % key[:2])
    print("lifted_ptr_x4_1753_check: %d entries, %s" % (len(allres), "FAIL" if bad else "ok"))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
