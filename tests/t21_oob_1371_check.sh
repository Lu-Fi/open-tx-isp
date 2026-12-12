#!/bin/sh
# #1371/#1372/#1374 guard: T21 objects that lifted code writes must be as large as the vendor writes.
# Vendor tx-isp-t21.ko: gib_deir_r/g/b.1883x .bss 0x600c/0x6090/0x6114 size 0x84 (33 words, filled by
# tiziano_gib_deir_interpolate); tisp_lsc_param_array_get/set (0x17ed0/0x17fe8, jump tables .rodata 0xb74/0xb98)
# and tisp_af_param_array_get/set (0x2f2e0/0x2f484, .rodata 0x1900/0x194c) id -> object/size tables below.
HERE=$(cd "$(dirname "$0")" && pwd)
SRC=${T21_SRC:-$HERE/../driver/t21/tx_isp_t21_recovered.c}
python3 -I - "$SRC" <<'PY'
import re, sys
s = open(sys.argv[1], errors="replace").read()
W = {"uint32_t": 4, "int32_t": 4, "uintptr_t": 4, "unsigned char": 1, "uint8_t": 1, "uint16_t": 2}
def size(name):
    m = re.search(r"^static (?:const )?(uint32_t|int32_t|uintptr_t|unsigned char|uint8_t|uint16_t)"
                  r"(?: __attribute__\(\(aligned\(\d+\)\)\))? " + re.escape(name) + r"(\[(\d+)\])?\s*[;=]", s, re.M)
    assert m, "no declaration of " + name
    return W[m.group(1)] * (int(m.group(3)) if m.group(3) else 1)
bad = []
for c in "rgb":
    if size("gib_deir_" + c) < 132: bad.append("gib_deir_%s < 132 B (vendor 0x84)" % c)
for m in re.finditer(r"tiziano_gib_deir_interpolate\(&?(\w+),", s):
    if size(m.group(1)) < 132: bad.append("interpolate output %s < 132 B" % m.group(1))
LSC = [("lsc_lut_num", 4), ("mesh_scale", 4), ("lut_stride", 4), ("mesh_size", 8), ("tiziano_lsc_ct_points", 16),
       ("a_linear", 8188), ("t_linear", 8188), ("d_linear", 8188), ("mesh_lsc_str", 36)]
AF = [("stAFParam_Zone", 144), ("stAFParam_ThresEnable", 52), ("stAFParam_FIR0_V", 20), ("stAFParam_FIR0_Ldg", 32),
      ("stAFParam_FIR0_Coring", 16), ("stAFParam_FIR1_V", 20), ("stAFParam_FIR1_Ldg", 32), ("stAFParam_FIR1_Coring", 16),
      ("stAFParam_IIR0_H", 40), ("stAFParam_IIR0_Ldg", 32), ("stAFParam_IIR0_Coring", 16), ("stAFParam_IIR1_H", 40),
      ("stAFParam_IIR1_Ldg", 32), ("stAFParam_IIR1_Coring", 16), ("AFParam_PointPos", 8), ("AFParam_Tilt", 20),
      ("AFParam_FvWmean", 60), ("AFParam_Fv", 12), ("AFWeight_Param", 900)]
def body(head):
    i = s.find(head)
    if i < 0: bad.append("missing " + head.strip()); return ""
    return s[i:s.index("\n}\n", i)]
lsc = body("static int t21_lsc_param_slot(")
got = re.findall(r"case (\d): \*obj = &?(\w+); \*size = (\d+);", lsc)
if [(o, int(z)) for _, o, z in got] != LSC: bad.append("lsc id table differs from the vendor: %s" % got)
af = body("static int t21_af_param_slot(")
objs = re.findall(r"\b(stAF\w+|AF\w+)\b", af.split("size_tab")[0])
sizes = [int(x) for x in re.findall(r"\d+", af.split("size_tab[19] = {")[1].split("}")[0])] if "size_tab[19] = {" in af else []
if list(zip(objs, sizes)) != AF: bad.append("af id table differs from the vendor")
for name, z in LSC + AF:
    if size(name) < z: bad.append("%s declared %d B < vendor copy %d B" % (name, size(name), z))
for fn in ("tisp_lsc_param_array_set", "tisp_af_param_array_set", "tisp_lsc_param_array_get", "tisp_af_param_array_get"):
    b = body("int32_t %s(int32_t param_id, " % fn)
    if re.search(r"(dst|src) = (\(\w+ \*\))?0x[0-9a-f]{4,}", b): bad.append(fn + ": raw stock address")
    if "af_array_fird1" in b or "T21_TP_BYTES" in b: bad.append(fn + ": wrong base object")
if bad:
    print("FAIL: " + "; ".join(bad)); sys.exit(1)
print("PASS: t21 DEIR outputs 132 B, LSC/AF param id tables vendor-equal (%d + %d ids)" % (len(LSC), len(AF)))
PY
