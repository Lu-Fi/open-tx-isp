#!/bin/sh
# check_t21_rev1224c.sh [--mutate]   (T21 driver review 2026-12-24: openimp #1973, #1987, #1989)
#  - #1973: the netlink tuning entries tisp_ae_param_array_get / _set forward to the rewritten twins of the ioctl
#    path; the second, older tiziano_ae_set_hardware_param / tiziano_deflicker_expt are gone.  Oracle: the vendor
#    functions (tx-isp-t21.ko 0x2d73c / 0x2d8fc) against our GLOBAL entries (oracle_t21_ae_param.py --public).
#  - #1987: every event block handed to tisp_event_push has 12 words (it reads words 4..11).
#  - #1989: the "not support" / "can not support" error prints use the vendor's argument order (format, function,
#    line, id) and isp_printf; none goes to printk with the level as format.
# --mutate: source mutants must fail the guard; built mutants (tests/t21_rev1224_obj.sh) must fail the oracle.
# Oracle inputs: T21_OEM_KO, T21_RECOVERED_NOINL_O, python3 unicorn + pyelftools; else SKIP.
N=check_t21_rev1224c
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); R=$(cd "$H/.." && pwd); D=$R/driver/t21; AO=$R/tools/ko_emu/oracle_t21_ae_param.py
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
src() {	# src <dir with the T21 sources>
	python3 - "$1" <<'PY'
import re, sys
d = sys.argv[1]; r = open(d + "/tx_isp_t21_recovered.c").read(); inc = open(d + "/tx_isp_t21_adr_oem.inc").read(); bad = []
for name in ("tiziano_ae_set_hardware_param", "tiziano_deflicker_expt"):
    if re.search(r"^(static )?(noinline )?int32_t %s\(" % name, r, re.M): bad.append("second %s in tx_isp_t21_recovered.c" % name)
for op, args in (("get", r"\(uint32_t\)param_id,\s*\(uint32_t\)\(uintptr_t\)dst, \(uint32_t\)\(uintptr_t\)size_out, 0\)"),
                 ("set", r"\(uint32_t\)param_id,\s*\(uint32_t\)data, \(uint32_t\)\(uintptr_t\)len, 0\)")):
    m = re.search(r"^int32_t tisp_ae_param_array_%s\([^)]*\)\n\{\n(.*?)^\}" % op, r, re.M | re.S)
    if not m or not re.fullmatch(r"\treturn \(int32_t\)LIFT_CALL\(L_tisp_ae_param_array_%s, %s;\n" % (op, args), m.group(1)):
        bad.append("tisp_ae_param_array_%s is not the forwarder" % op)
for t in (r, inc):
    for m in re.finditer(r"uint32_t (\w+)\[(\d+)\] = \{ 0 \};[^\n]*\n(?:.*\n){0,200}?.*tisp_event_push\(.*\b\1\b", t):
        if int(m.group(2)) < 12: bad.append("event block %s[%s] is shorter than 12 words" % (m.group(1), m.group(2)))
if re.search(r"\bev\[8\]", inc): bad.append("ev[8] event block")
if re.search(r"printk\)\(\(uintptr_t\)\(\(void \*\)", r): bad.append("printk with the level as format")
if re.search(r'isp_printf\)?\(\(?(?:\(uintptr_t\)\()?2\)?, (?:\(uintptr_t\)\()?"tisp_', r): bad.append("function name as format")
for m in re.finditer(r'"%s,%d: \w+ not support param id %d\\n"\)?,\s*(?:\(uintptr_t\)\()?(?:"\w+"|\w+)\)?,\s*(?:\(uintptr_t\)\()?(\w+)\)?,\s*(?:\(uintptr_t\)\()?(\w+)\)?\)', r):
    if not m.group(1).isdigit() or m.group(2).isdigit(): bad.append("line / id swapped: %s, %s" % m.groups())
n = len(re.findall(r'not support param id %d\\n"\)?,', r))
if n < 20: bad.append("only %d 'not support param id' prints seen" % n)
for b in bad: print("  " + b)
sys.exit(1 if bad else 0)
PY
}
src "$D" || { echo "$N: FAILED (source guard)"; exit 1; }
echo "$N: source ok"
if [ $mut = 1 ]; then
	sm() { mkdir -p "$W/v"; cp "$D/tx_isp_t21_recovered.c" "$D/tx_isp_t21_adr_oem.inc" "$W/v/"; sed -i "$3" "$W/v/$2"
		cmp -s "$W/v/$2" "$D/$2" && { echo "$N: source mutation $1 did not change $2"; exit 1; }
		src "$W/v" > /dev/null && { echo "$N: source mutation $1 survived"; exit 1; }; echo "$N: source mutation $1 killed"; }
	sm event_block_8 tx_isp_t21_adr_oem.inc '0,/uint32_t ev\[12\] = { 0 };/s//uint32_t ev[8] = { 0 };/'
	sm hldc_line_id_swapped tx_isp_t21_recovered.c 's/"tisp_hldc_param_array_get", 94, param_id);/"tisp_hldc_param_array_get", param_id, 94);/'
	sm gib_line_id_swapped tx_isp_t21_recovered.c 's/(uintptr_t)("tisp_gib_param_array_set"), (uintptr_t)(569), (uintptr_t)(param_id));/(uintptr_t)("tisp_gib_param_array_set"), (uintptr_t)(param_id), (uintptr_t)(569));/'
	sm wb_mode_name_as_format tx_isp_t21_recovered.c 's/isp_printf(2, "%s:%d::Can not support this mode!!!\\n", "tisp_s_wb_mode", 959);/isp_printf(2, "tisp_s_wb_mode", "%s:%d::Can not support this mode!!!\\n");/'
	sm mdns_printk tx_isp_t21_recovered.c 's/isp_printf(2, "%s,%d: mdns not support param id %d\\n", "tisp_mdns_param_array_get", 2392, param_id);/((uintptr_t (*)(uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t))printk)((uintptr_t)((void *)(uintptr_t)2), (uintptr_t)("%s,%d: mdns not support param id %d\\n"), (uintptr_t)("tisp_mdns_param_array_get"), (uintptr_t)(2392), (uintptr_t)(param_id));/'
	sm ae_set_own_body tx_isp_t21_recovered.c '/^int32_t tisp_ae_param_array_set(int32_t param_id, int32_t data, int32_t \*len)$/,/^}/{s/^\treturn (int32_t)LIFT_CALL(L_tisp_ae_param_array_set, (uint32_t)param_id,$/\ttrig = 1;\n&/}'
	sm second_hw_param tx_isp_t21_recovered.c 's/^int32_t tisp_ae_param_array_set(int32_t param_id, int32_t data, int32_t \*len)$/int32_t tiziano_ae_set_hardware_param(void) { return 0; }\n&/'
fi
KO=${T21_OEM_KO:-}
if [ ! -r "$KO" ] || [ ! -r "${T21_RECOVERED_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "$N: SKIP (T21_OEM_KO / T21_RECOVERED_NOINL_O / python3 unicorn+pyelftools missing)"
	[ -z "${T21_ORACLE_STRICT:-}" ] || exit 1; exit 0
fi
out=$(python3 "$AO" "$KO" "$T21_RECOVERED_NOINL_O" --public 2>&1 | tail -1)
case "$out" in *" cases, 0 mismatches;"*"get/ok:"*"set/ok:"*) ;; *) echo "$N: FAILED (netlink AE entries differ from the vendor: $out)"; exit 1 ;; esac
echo "$N: ok ($out)"
[ $mut = 1 ] || exit 0
B=$H/t21_rev1224_obj.sh
sh "$B" --noinline "$R" "$W/probe.o" > "$W/probe.log" 2>&1; brc=$?
if [ $brc = 3 ]; then
	echo "$N --mutate: SKIP (no T21 compile recipe: T21_KCC / T31_KCC / T21_KBUILD_CMD)"
	[ -z "${T21_ORACLE_STRICT:-}" ] || exit 1; exit 0
fi
[ $brc = 0 ] || { tail -3 "$W/probe.log"; echo "$N --mutate: FAILED (the tree does not build)"; exit 1; }
k=0; n=0; U=tx_isp_t21_recovered.c
mutant() {	# <label> <sed script>
	n=$((n + 1)); M=$W/j$n/m; mkdir -p "$M/driver/t21"
	(
	for e in "$R"/*; do [ "$(basename "$e")" = driver ] || ln -s "$e" "$M/"; done
	for e in "$R"/driver/*; do [ "$(basename "$e")" = t21 ] || ln -s "$e" "$M/driver/"; done
	cp -a "$D/." "$M/driver/t21/"; sed -i "$2" "$M/driver/t21/$U"
	if cmp -s "$M/driver/t21/$U" "$D/$U"; then echo "$N: mutation $1 did not change $U"; exit; fi
	sh "$B" --noinline "$M" "$M.o" > "$M.log" 2>&1 || { echo "$N: mutation $1 does not build"; tail -3 "$M.log"; exit; }
	out=$(python3 "$AO" "$KO" "$M.o" --public --n 1500 2>&1 | tail -1)
	case "$out" in *" cases, 0 mismatches;"*) echo "$N: mutation $1 survived" ;; *" cases, "[1-9]*" mismatches;"*) echo "$N: mutation $1 killed ($(echo "$out" | cut -d';' -f1))" ;; *) echo "$N: mutation $1 broke the oracle: $out" ;; esac
	) > "$W/r.$n" 2>&1 &
}
mutant set_calls_get '/^int32_t tisp_ae_param_array_set(int32_t param_id, int32_t data, int32_t \*len)$/,/^}/s/LIFT_CALL(L_tisp_ae_param_array_set,/LIFT_CALL(L_tisp_ae_param_array_get,/'
mutant get_calls_set '/^int32_t tisp_ae_param_array_get(int32_t param_id, void \*dst, int32_t \*size_out)$/,/^}/s/LIFT_CALL(L_tisp_ae_param_array_get,/LIFT_CALL(L_tisp_ae_param_array_set,/'
mutant set_id_off_by_one '/^int32_t tisp_ae_param_array_set(int32_t param_id, int32_t data, int32_t \*len)$/,/^}/s/(uint32_t)param_id,$/(uint32_t)param_id + 1,/'
mutant get_length_pointer '/^int32_t tisp_ae_param_array_get(int32_t param_id, void \*dst, int32_t \*size_out)$/,/^}/s/(uint32_t)(uintptr_t)dst, (uint32_t)(uintptr_t)size_out, 0);/(uint32_t)(uintptr_t)dst, (uint32_t)(uintptr_t)dst, 0);/'
wait
i=0; while [ $i -lt $n ]; do i=$((i + 1)); cat "$W/r.$i"; grep -q "^$N: mutation [a-z0-9_]* killed (" "$W/r.$i" && k=$((k + 1)); done
[ $k = $n ] && [ $k -gt 0 ] || { echo "$N --mutate: FAILED ($k of $n mutations killed)"; exit 1; }
echo "$N --mutate: $k/$k source mutations killed"
