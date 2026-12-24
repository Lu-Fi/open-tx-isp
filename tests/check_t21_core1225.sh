#!/bin/sh
# check_t21_core1225.sh [--mutate]   (T21 driver review lows 2026-12-24: openimp #1984)
#  Oracle (tools/ko_emu/oracle_t21_core1225.py, vendor tx-isp-t21.ko vs ours): A5 find_subdev_link_pad real strcmp
#  (0x97c4), A6 tx_isp_request_irq errno -22 / -4 (0x69d4 / 0x6a70), A7 tx_isp_video_link_stream returns 0 after
#  the walk (0x9478), A17 sensor_set_analog_gain full 32-bit value (0x8f90).
#  Source guard: A8 STREAMON sets the streaming bit only after the remote accepted (0x8a54-0x8a60), A16 the
#  sen_reg proc parser never reads past the copied bytes.
# --mutate: source mutants must fail the guard; built mutants (tests/t21_rev1224_obj.sh) must fail the oracle.
# Oracle inputs: T21_OEM_KO, T21_RECOVERED_NOINL_O, python3 unicorn + pyelftools; else SKIP (T21_ORACLE_STRICT=1: FAIL).
N=check_t21_core1225
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); R=$(cd "$H/.." && pwd); D=$R/driver/t21; AO=$R/tools/ko_emu/oracle_t21_core1225.py
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
src() {	# src <dir with tx_isp_t21_recovered.c>
	python3 - "$1" <<'PY'
import re, sys
r = open(sys.argv[1] + "/tx_isp_t21_recovered.c").read(); bad = []
m = re.search(r"\tcase 0x80045612: \{\n(.*?)\n\t\}\n", r, re.S)
b = m.group(1) if m else ""
i_ev, i_err, i_bit = b.find("0x3000003"), b.find("__vb2_queue_cancel"), b.find("ch->streaming |= 1;")
if not (0 <= i_ev < i_err < i_bit): bad.append("A8: STREAMON sets ch->streaming before the remote accepted")
for op in ("r", "w"):
    if not re.search(r'strncmp\(buf, "%s sen_reg", 9\)\) \{[^\n]*\n(?:[^\n]*\n){0,3}?\t\treg = simple_strtoull\(count > 10 \? buf \+ 10 : buf \+ count, ' % op, r):
        bad.append("A16: '%s sen_reg' reads buf + 10 unchecked" % op)
if "val = simple_strtoull(*end ? end + 1 : end, NULL, 0);" not in r: bad.append("A16: 'w sen_reg' reads end + 1 unchecked")
print("\n".join(bad)); sys.exit(1 if bad else 0)
PY
}
src "$D" || { echo "$N: FAILED (source guard)"; exit 1; }
echo "$N: source ok"
if [ $mut = 1 ]; then
	sm() { mkdir -p "$W/v"; cp "$D/tx_isp_t21_recovered.c" "$W/v/"; perl -0pi -e "$2" "$W/v/tx_isp_t21_recovered.c"
		cmp -s "$W/v/tx_isp_t21_recovered.c" "$D/tx_isp_t21_recovered.c" && { echo "$N: source mutation $1 did not change the file"; exit 1; }
		src "$W/v" > /dev/null && { echo "$N: source mutation $1 survived"; exit 1; }; echo "$N: source mutation $1 killed"; }
	sm streaming_first 's/(\t\t\t__enqueue_in_driver\(\(uintptr_t\)buffer\);\n\t\t\}\n)/$1\t\tch->streaming |= 1;\n/; s/(\t\tch->streaming \|= 1;\n\t\tch->state = 4;)/\t\tch->state = 4;/'
	sm r_buf10 's/(\t\treg = simple_strtoull\()count > 10 \? buf \+ 10 : buf \+ count(, NULL, 0\);)/$1buf + 10$2/'
	sm w_end1 's/val = simple_strtoull\(\*end \? end \+ 1 : end, NULL, 0\);/val = simple_strtoull(end + 1, NULL, 0);/'
fi
KO=${T21_OEM_KO:-}
if [ ! -r "$KO" ] || [ ! -r "${T21_RECOVERED_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "$N: SKIP (T21_OEM_KO / T21_RECOVERED_NOINL_O / python3 unicorn+pyelftools missing)"
	[ -z "${T21_ORACLE_STRICT:-}" ] || exit 1; exit 0
fi
ok() { grep -c ' 0 mismatches in ' "$1"; }
python3 "$AO" "$KO" "$T21_RECOVERED_NOINL_O" > "$W/base.log" 2>&1; brc=$?
[ $brc = 0 ] && [ "$(ok "$W/base.log")" = 4 ] || { cat "$W/base.log" | tail -6; echo "$N: FAILED (oracle rc $brc)"; exit 1; }
echo "$N: ok ($(tr '\n' ' ' < "$W/base.log" | sed 's/oracle_t21_core1225 //g'))"
[ $mut = 1 ] || exit 0
B=$H/t21_rev1224_obj.sh
sh "$B" --noinline "$R" "$W/probe.o" > "$W/probe.log" 2>&1; brc=$?
if [ $brc = 3 ]; then
	echo "$N --mutate: SKIP (no T21 compile recipe: T21_KCC / T31_KCC / T21_KBUILD_CMD)"
	[ -z "${T21_ORACLE_STRICT:-}" ] || exit 1; exit 0
fi
[ $brc = 0 ] || { tail -3 "$W/probe.log"; echo "$N --mutate: FAILED (the tree does not build)"; exit 1; }
k=0; n=0; U=tx_isp_t21_recovered.c
mutant() {	# <label> <oracle part> <perl -0 script>
	n=$((n + 1)); M=$W/j$n/m; mkdir -p "$M/driver/t21"
	(
	for e in "$R"/*; do [ "$(basename "$e")" = driver ] || ln -s "$e" "$M/"; done
	for e in "$R"/driver/*; do [ "$(basename "$e")" = t21 ] || ln -s "$e" "$M/driver/"; done
	cp -a "$D/." "$M/driver/t21/"; perl -0pi -e "$3" "$M/driver/t21/$U"
	if cmp -s "$M/driver/t21/$U" "$D/$U"; then echo "$N: mutation $1 did not change $U"; exit; fi
	sh "$B" --noinline "$M" "$M.o" > "$M.log" 2>&1 || { echo "$N: mutation $1 does not build"; tail -3 "$M.log"; exit; }
	python3 "$AO" "$KO" "$M.o" --n 1500 > "$M.out" 2>&1
	l=$(grep "^oracle_t21_core1225 $2: " "$M.out" | tail -1)
	case "$l" in *": 0 mismatches in "*) echo "$N: mutation $1 survived ($l)" ;; *": "[1-9]*" mismatches in "*) echo "$N: mutation $1 killed ($l)" ;; *) echo "$N: mutation $1 broke the oracle: $(tail -1 "$M.out")" ;; esac
	) > "$W/r.$n" 2>&1 &
}
mutant pad_prefix pad 's/            if \(have_ch == 0\)\n                break;\n            have_ch = \(u8\)\*have;\n/            have_ch = (u8)*have;\n            if (have_ch == 0) {\n                have_ch = want_ch;\n                break;\n            }\n/'
mutant irq_enotty irq 's/return -EINVAL;\t\/\* stock 0x69d4/return -ENOTTY;\t\/\* stock 0x69d4/'
mutant irq_efault irq 's/ret = -EINTR;\t\/\* stock 0x6a70/ret = -EFAULT;\t\/\* stock 0x6a70/'
mutant link_last link 's/\treturn 0;\t\/\* stock 0x9478/\treturn result;\t\/\* stock 0x9478/'
mutant again_mask again 's/u32 value = param44;\t\/\* stock 0x8f90/u32 value = param44 & 0xffff;\t\/\* stock 0x8f90/'
wait
i=0; while [ $i -lt $n ]; do i=$((i + 1)); cat "$W/r.$i"; grep -q "^$N: mutation [a-z0-9_]* killed (" "$W/r.$i" && k=$((k + 1)); done
[ $k = $n ] && [ $k -gt 0 ] || { echo "$N --mutate: FAILED ($k of $n mutations killed)"; exit 1; }
echo "$N --mutate: $k/$k built mutations killed"
