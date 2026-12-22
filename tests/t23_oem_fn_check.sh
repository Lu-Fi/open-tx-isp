#!/bin/sh
# openimp #539 (translator N): rewritten T23 OEM-layer functions with pointer / stack arguments match the vendor
# tx-isp-t23.ko on the states of tools/ko_emu/oracle_t23_oem_fn.py: AE functions of
# driver/t23/tx_isp_t23_ae_oem.inc (all AE objects random) and ADR / defog functions of tx_isp_t23_adr_oem.inc (both
# OEM data blobs random); per-function state rules; call log, written words, heap buffers, result.
# t23_oem_<fn>_vendor.crc = frozen vendor results (oracle --freeze, which also proves the compiled MIPS object
# against the vendor in Unicorn).  "fn:ld" = our ADR / defog copy of a function both layers have.
# --mutate: every line of t23_oem_fn_mutations.txt ("fn<TAB>sed expr") must fail.
set -e
cd "$(dirname "$0")"
AE=../driver/t23/tx_isp_t23_ae_oem.inc
LD=../driver/t23/tx_isp_t23_adr_oem.inc
FNS="tisp_ae_target tisp_set_ae0_ag tisp_ae_g_scene_luma tiziano_deflicker_expt fix_point_mult2 tiziano_ae_para_addr
     fix_point_mult2_64 fix_point_div_64 fix_point_div_64:ld tisp_adr_param_array_get tisp_adr_param_array_set tisp_defog_param_array_get
     tisp_defog_param_array_set tiziano_adr_gamma_refresh tisp_s_defog_str_internal defog_wei_interpcot"
layer_of() { case $1 in *:ld|*_param_array_[gs]et|tiziano_adr_gamma_refresh|tisp_s_defog_str_internal|defog_wei_interpcot) echo ld;; *) echo ae;; esac; }
src_of() { [ "$(layer_of "$1")" = ld ] && echo $LD || echo $AE; }
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
check() {	# check SRC FN[:ld]
	fn=${2%:ld}; layer=$(layer_of "$2")
	python3 - "$1" "$T" "$fn" "$layer" <<'PY'
import re, sys
s = open(sys.argv[1]).read(); T = sys.argv[2]; fn = sys.argv[3]; ld = sys.argv[4] == "ld"
pure = fn in ("fix_point_mult2", "fix_point_mult2_64", "fix_point_div_64")		# no object is read or written
obj = [(0, 0x2c120, "blob_data_2c120", 28064), (1, 0x10a30, "blob_bss_10a30", 19216)] if ld else []
for m in re.finditer(r'\{ 0x(1[49][0-9a-f]{6})u, (\d+)u, [^\n]*?&oem_(\w+) \+ 0', "" if ld else s):
    va = int(m.group(1), 16); obj.append((va >= 0x19000000, va & 0xffffff, m.group(3), int(m.group(2))))
obj.sort()
if pure: obj = []
o = ""; t = "static const struct obj objs[] = {\n"; off = 0; pfx = "oemd_" if ld else "oem_"
for _, _, name, size in obj:		# the oracle's object order; packed, 8-byte aligned
    o += "#undef %s%s\n#define %s%s ((uint8_t *)(LO + %#x))\n" % (pfx, name, pfx, name, off)
    t += '\t{ "%s", %#x, %d },\n' % (name, off, size); off += (size + 7) & ~7
open(T + "/t23_oem_fn_objs.inc", "w").write(o + t + "};\n")
L = "LD_" if ld else "LA_"
def fn_text(name):		# the definition of a driver function
    m = re.search(r'^static noinline uint64_t\s+%s%s\(uint32_t [^;{]*\)\n\{\n' % (L, name), s, re.M)
    return s[m.start():s.index('\n}\n', m.end()) + 3]
def cut(start, name):		# from the start text to the end of the function
    d = s.index(start); e = s.index('\n%s%s(uint32_t ' % (L, name), d)
    return s[d:s.index('\n}\n', e) + 3]
START = {'tisp_ae_target': '/* EV nodes of the AE target curve', 'tisp_set_ae0_ag': '/*\n * tisp_set_ae0_ag gets the argument block',
         'tisp_ae_g_scene_luma': '/* scene luma history: 15 words', 'tiziano_deflicker_expt': '#define T23_AE_DFK_MAX_NODES',
         'fix_point_mult2': '/*\n * OEM fix_point_mult2 (vendor', 'tiziano_ae_para_addr': '/* IspAeStatic: byte offsets of the per-zone',
         'fix_point_div_64': '/*\n * OEM fix_point_div_64 (vendor', 'fix_point_mult2_64': '/*\n * OEM fix_point_mult2_64 (vendor', 'tiziano_adr_gamma_refresh': '#define T23_ADR_GAMMA_NODES',
         'tisp_s_defog_str_internal': '#define T23_DEFOG_TRSY_WORDS', 'defog_wei_interpcot': '#define T23_DEFOG_WEI_LEVELS'}
dep = ""
if pure:
    text = cut(START[fn], fn)
elif ld:		# the address macros; the shared block helpers; the tables and functions of the ADR or the defog image
    dep = "".join(l + "\n" for l in s.split("\n") if l.startswith(("#define T23_LD_DATA(", "#define T23_LD_BSS(")))
    if fn.endswith(("_param_array_get", "_param_array_set")):
        com = s.index('/*\n * The tuning tool reads and writes all ADR'); adr = s.index('/* the ADR parameter image of the tuning tool')
        text = s[com:adr] + cut('/* the %s parameter image of the tuning tool' % ("ADR" if "_adr_" in fn else "defog"), fn)
    else:
        if fn == 'tisp_s_defog_str_internal': dep += fn_text('defog_itp')
        text = cut(START[fn], fn)
else:			# the driver's helpers the functions call (lifted, self-contained)
    dep = "".join(fn_text(n) for n in ("fix_point_mult2_32", "fix_point_div_32", "fix_point_mult3_32", "tisp_ae_g_luma"))
    text = cut(START[fn], fn)
open(T + "/t23_oem_fn_dep.inc", "w").write(dep)
open(T + "/t23_oem_fn.inc", "w").write(text)
PY
	case $fn in tisp_ae_target|*_param_array_[gs]et|tiziano_adr_gamma_refresh|tisp_s_defog_str_internal) r=1;; fix_point_mult2|fix_point_mult2_64|fix_point_div_64) r=2;; *) r=0;; esac
	[ $layer = ld ] && r="$r -DLAYER_LD"
	gcc -O1 -w -I"$T" -DFN=$fn -DFN_$fn -DFN_RES=$r -o "$T/h" t23_oem_fn_host.c -lz
	"$T/h" "$(wc -l < t23_oem_${fn}_vendor.crc)" > "$T/got.txt"
	cmp -s "$T/got.txt" t23_oem_${fn}_vendor.crc || { echo "FAIL: T23 $2 differs from the vendor ($(diff "$T/got.txt" t23_oem_${fn}_vendor.crc | grep -c '^<') states)"; return 1; }
	echo "t23_oem_fn $2: PASS ($(wc -l < t23_oem_${fn}_vendor.crc) states)"
}
if [ "$1" = "--mutate" ]; then
	n=0
	while IFS='	' read -r f m; do
		sed "$m" "$(src_of "$f")" > "$T/m.inc"
		cmp -s "$(src_of "$f")" "$T/m.inc" && { echo "FAIL: mutation does not apply: $f $m"; exit 1; }
		if check "$T/m.inc" "$f" > "$T/mut.log" 2>&1; then echo "FAIL: mutation survived: $f $m"; exit 1; fi
		grep -q 'differs from the vendor' "$T/mut.log" || { echo "FAIL: mutation did not build: $f $m"; cat "$T/mut.log"; exit 1; }
		n=$((n + 1))
	done < t23_oem_fn_mutations.txt
	echo "t23_oem_fn: $n/$n mutations killed"
else
	[ $# -gt 0 ] && FNS="$*"
	for f in $FNS; do check "$(src_of "$f")" "$f"; done
fi
