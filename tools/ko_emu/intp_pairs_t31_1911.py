#!/usr/bin/env python3
"""intp_pairs_t31_1911.py VENDOR_T31_KO OBJDUMP TUNING_C

openimp #1911: which list each tisp_simple_intp call of the T31 gain interpolators reads and which value it sets, stock
tx-isp-t31.ko against driver/t31/tx_isp_tuning.c.  The oracle block intpsra compares the gain split only (the lists are
dummies there), so a list read for the wrong value would pass it.  Stock side: the relocations of each function are
followed from the third argument to the store of the result; our side: the text of the function.  A list the stock
reads directly may be our pointer NAME_now only when every assignment of that pointer in the file is NAME.
Exit 1 with the differing values; nothing of the module is stored here.
"""
import re, subprocess, sys

FN = {"tisp_sdns_intp": 71, "tisp_mdns_intp": 377, "tisp_sharpen_intp": 31, "tisp_dpc_intp": 19, "tisp_ydns_intp": 14, "tisp_rdns_intp": 11}
# our names of two stock values (the stock name is taken by an unused array of ours)
VALUE = {"mdns_c_false_edg_thres1_intp_scalar": "mdns_c_false_edg_thres1_intp", "mdns_y_ass_wei_adj_value1_intp_scalar": "mdns_y_ass_wei_adj_value1_intp"}
CLOBBER = "v1 a0 a1 a2 a3 t0 t1 t2 t3 t4 t5 t6 t7 t8 t9".split()


def stock(dis, fn):
    a = dis.index("<%s>:\n" % fn); b = dis.find("\n\n", a); ins = []
    for l in dis[a:b if b > 0 else len(dis)].split("\n")[1:]:
        m = re.match(r"\s+[0-9a-f]+: (R_MIPS_\w+)\s+(\S+)", l)
        if m:
            ins[-1][2] = m[2]; continue
        m = re.match(r"\s+[0-9a-f]+:\s+(\S+)\s*(.*)", l)
        if m: ins.append([m[1], m[2].split(","), None])
    seq = []; i = 0
    while i < len(ins):                     # the delay slot runs before the call
        if ins[i][0] in ("jalr", "jr", "jal") and i + 1 < len(ins): seq += [ins[i + 1], ins[i]]; i += 2
        else: seq.append(ins[i]); i += 1
    r = {}; stack = {}; out = {}
    for op, a, rel in seq:
        mem = re.match(r"(-?\d+)\((\w+)\)", a[-1]) if op in ("lw", "sw") else None
        off, base = (int(mem[1]), mem[2]) if mem else (0, "")
        if op == "jalr":
            res = ("RES", r.get("a2")) if r.get(a[-1]) == ("&", "tisp_simple_intp") else None
            for x in CLOBBER: r[x] = None
            r["v0"] = res
        elif op == "lui": r[a[0]] = None
        elif op == "addiu" and rel: r[a[0]] = ("&", rel + ("+%s" % a[2] if a[2] != "0" else ""))
        elif op == "addiu": r[a[0]] = None
        elif op == "move": r[a[0]] = r.get(a[1])
        elif op == "lw": r[a[0]] = stack.get(off) if base == "sp" else ("*", rel + ("+%d" % off if off else "")) if rel else None
        elif op == "sw":
            v = r.get(a[0])
            if base == "sp": stack[off] = v
            elif v and v[0] == "RES":
                if not rel or v[1] is None: sys.exit("%s: a result or list the walk cannot name" % fn)
                out[rel + ("+%d" % off if off else "")] = v[1]
    return out


def ours(src, fn):
    a = re.search(r"\n[a-z][^\n;]*\b%s\([^;{]*\)\n\{" % fn, src)
    if not a: sys.exit("%s: not in the driver" % fn)
    b = re.sub(r"/\*.*?\*/", "", src[a.end():src.index("\n}\n", a.end())], flags=re.S); out = {}
    for m in re.finditer(r"(\w+)\s*=\s*tisp_simple_intp\([^,]*,[^,]*,\s*([^;]*)\);|INTP(?:_NULL)?\((\w+),\s*([^)]*)\)", b):
        d = m[1] or m[3]; l = re.sub(r"^\([^)]*\)", "", (m[2] or m[4]).strip())
        out[VALUE.get(d, d)] = re.sub(r"\W", "", l)
    return out


def main():
    ko, od, c = sys.argv[1:4]; src = open(c).read(); bad = n = 0
    dis = subprocess.run([od, "-dr", "--no-show-raw-insn", ko], capture_output=True, text=True, check=True).stdout
    for fn, want in FN.items():
        s, o = stock(dis, fn), ours(src, fn)
        if len(s) != want: sys.exit("%s: %d stock values found, %d expected" % (fn, len(s), want))
        for d in sorted(set(s) | set(o)):
            k, sl = s.get(d, ("", None)); ol = o.get(d); ok = sl == ol
            if not ok and sl and k == "&" and ol == sl + "_now":
                ok = set(re.findall(r"^\s+%s\s*=\s*&?(\w+)\s*;" % ol, src, re.M)) == {sl}
            n += ok; bad += not ok
            if not ok: print("%s: %s from stock %s, ours %s" % (fn, d, sl, ol))
    print("intp_pairs_t31_1911: %d values read the stock list, %d differ" % (n, bad))
    sys.exit(1 if bad else 0)


main()
