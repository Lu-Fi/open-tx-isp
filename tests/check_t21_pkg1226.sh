#!/bin/sh
# check_t21_pkg1226.sh [--mutate]   (T21 driver package 2026-12-26: openimp #1972 #1984 #1985 #1986 #1988 #1997 #2531)
#  Oracle (tools/ko_emu/oracle_t21_pkg1226.py, vendor tx-isp-t21.ko vs ours, one line per part): AF statistics interrupt,
#  exposure time, refused activate, tuning node after a slake, netlink tuning message check.
#  Source guard: the places without an oracle part (bin loader buffer, probe error path, DESTROY_LINKS result, isp-m0).
# --mutate: source mutants must fail the guard; built mutants (tests/t21_rev1224_obj.sh) must fail the oracle.
# Oracle inputs: T21_OEM_KO, T21_RECOVERED_NOINL_O, python3 unicorn + pyelftools; else SKIP (T21_ORACLE_STRICT=1: FAIL).
N=check_t21_pkg1226
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); R=$(cd "$H/.." && pwd); D=$R/driver/t21; AO=$R/tools/ko_emu/oracle_t21_pkg1226.py
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
src() {	# src <dir with tx_isp_t21_recovered.c>
	python3 - "$1" <<'PY'
import re, sys
r = re.sub(r"/\*.*?\*/", "", open(sys.argv[1] + "/tx_isp_t21_recovered.c").read(), flags=re.S); bad = []
def body(sig):
    m = re.search(re.escape(sig) + r"\n\{\n(.*?)\n\}\n", r, re.S); return m.group(1) if m else ""
b = body("int32_t tiziano_load_parameters(void)")
if "header = vmalloc(" not in b or "vfree(header)" not in b or "kmalloc" in b or "kfree" in b: bad.append("#1997: the bin loader needs a contiguous buffer")
if not re.search(r"result = tx_isp_create_graph_and_nodes\(root\);\s*if \(result\) \{\s*globe_ispdev = NULL;", r): bad.append("#1986: globe_ispdev dangles after a failed probe")
if not re.search(r"ret = tx_isp_video_link_destroy_isra_1\(base\);[^}]*?\n\t\treturn ret;\s*case 0x800456d2:", r): bad.append("#1984: DESTROY_LINKS drops the result")
if "debug : %d,%d,(%d,%d,%d),%d,%d(%u),%d" not in body("int32_t isp_info_show(struct seq_file *m)") or "isp_fifostatus" in r: bad.append("#1985: no 'debug :' line / shadow FIFO array")
if not re.search(r"t21_param_msg_ok\(nlmsg_data\(nlh\), nlmsg_len\(nlh\)\) \?\s*event_cb", body("int netlink_rcv_msg(void *param66)")): bad.append("#1988: tuning message not checked")
if "system_irq_func_set(19, af_interrupt_static);" not in body("int32_t tiziano_af_init(uint32_t param116, uint32_t param117)"): bad.append("#1972: AF interrupt not registered")
print("\n".join(bad)); sys.exit(1 if bad else 0)
PY
}
src "$D" || { echo "$N: FAILED (source guard)"; exit 1; }
echo "$N: source ok"
if [ $mut = 1 ]; then
	sm() { mkdir -p "$W/v"; cp "$D/tx_isp_t21_recovered.c" "$W/v/"; perl -0pi -e "$2" "$W/v/tx_isp_t21_recovered.c"
		cmp -s "$W/v/tx_isp_t21_recovered.c" "$D/tx_isp_t21_recovered.c" && { echo "$N: source mutation $1 did not change the file"; exit 1; }
		src "$W/v" > /dev/null && { echo "$N: source mutation $1 survived"; exit 1; }; echo "$N: source mutation $1 killed"; }
	sm bin_kmalloc 's/header = vmalloc\(\(size_t\)size64\);/header = private_kmalloc((size_t)size64, 0xd0);/'
	sm ispdev_dangles 's/\t\tglobe_ispdev = NULL;[^\n]*\n//'
	sm destroy_zero 's/(ioctl DESTROY_LINKS ret=%d", ret\);\n\t\treturn )ret;/${1}0;/'
	sm no_debug_line 's/debug : %d/debug: %d/'
	sm msg_unchecked 's/t21_param_msg_ok\(nlmsg_data\(nlh\), nlmsg_len\(nlh\)\) \?/1 ?/'
	sm af_not_registered 's/\tsystem_irq_func_set\(19, af_interrupt_static\);\n//'
fi
KO=${T21_OEM_KO:-}
if [ ! -r "$KO" ] || [ ! -r "${T21_RECOVERED_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "$N: SKIP (T21_OEM_KO / T21_RECOVERED_NOINL_O / python3 unicorn+pyelftools missing)"
	[ -z "${T21_ORACLE_STRICT:-}" ] || exit 1; exit 0
fi
ok() { grep -c ' 0 mismatches in ' "$1"; }
python3 "$AO" "$KO" "$T21_RECOVERED_NOINL_O" > "$W/base.log" 2>&1; brc=$?
[ $brc = 0 ] && [ "$(ok "$W/base.log")" = 6 ] || { cat "$W/base.log" | tail -6; echo "$N: FAILED (oracle rc $brc)"; exit 1; }
echo "$N: ok ($(tr '\n' ' ' < "$W/base.log" | sed 's/oracle_t21_pkg1226 //g'))"
[ $mut = 1 ] || exit 0
B=$H/t21_rev1224_obj.sh
sh "$B" --noinline "$R" "$W/probe.o" > "$W/probe.log" 2>&1; brc=$?
if [ $brc = 3 ]; then
	echo "$N --mutate: SKIP (no T21 compile recipe: T21_KCC / T31_KCC / T21_KBUILD_CMD)"
	[ -z "${T21_ORACLE_STRICT:-}" ] || exit 1; exit 0
fi
[ $brc = 0 ] || { tail -3 "$W/probe.log"; echo "$N --mutate: FAILED (the tree does not build)"; exit 1; }
k=0; n=0
mutant() {	# <label> <oracle part> <perl -0 script> [file]
	n=$((n + 1)); U=${4:-tx_isp_t21_recovered.c}; M=$W/j$n/m; mkdir -p "$M/driver/t21"
	(
	for e in "$R"/*; do [ "$(basename "$e")" = driver ] || ln -s "$e" "$M/"; done
	for e in "$R"/driver/*; do [ "$(basename "$e")" = t21 ] || ln -s "$e" "$M/driver/"; done
	cp -a "$D/." "$M/driver/t21/"; perl -0pi -e "$3" "$M/driver/t21/$U"
	if cmp -s "$M/driver/t21/$U" "$D/$U"; then echo "$N: mutation $1 did not change $U"; exit; fi
	sh "$B" --noinline "$M" "$M.o" > "$M.log" 2>&1 || { echo "$N: mutation $1 does not build"; tail -3 "$M.log"; exit; }
	python3 "$AO" "$KO" "$M.o" --n 60 --only "$2" > "$M.out" 2>&1
	l=$(grep "^oracle_t21_pkg1226 $2: " "$M.out" | tail -1)
	case "$l" in *": 0 mismatches in "*) echo "$N: mutation $1 survived ($l)" ;; *": "[1-9]*" mismatches in "*) echo "$N: mutation $1 killed ($l)" ;; *) echo "$N: mutation $1 broke the oracle: $(tail -1 "$M.out")" ;; esac
	) > "$W/r.$n" 2>&1 &
}
mutant ev_32bit ev 's/scaled = \(u64\)out->integration_time \* 1000000U/scaled = out->integration_time * 1000000U/'
mutant act_clocks act 's/\t\t\t\tprivate_clk_disable\(clks\[i - 1\]\);\n\t\t\treturn -1;/\t\t\t\t;\n\t\t\treturn -1;/'
mutant act_state act 's/\t\t\t\tcore->channels\[i\]\.state = 1;/\t\t\t\t;/'
mutant rel_open rel 's/tuning->state = ACCESS_ONCE\(t21_isp_clocks_off\) \? 1 : 2;/tuning->state = 2;/'
mutant csc_width csc 's/ && !ACCESS_ONCE\(t21_isp_clocks_off\)//' tx_isp_t21_tuning_ctl.h
mutant msg_len msg 's/if \(need > len - 0x18\)/if (need > len)/'
mutant msg_cap msg 's/ \|\| !capable\(CAP_NET_ADMIN\)//'
mutant msg_reg msg 's/\(arg\[2\] & 0x1ffff\) < 0x10000/1/'
mutant af_page af 's/page >= T21_AF_STAT_PAGES/page > 31/' tx_isp_t21_af.inc
mutant af_weight af 's/memcpy\(p->weight, AFWeight_Param/memcpy(p->weight, AFParam_FvWmean/' tx_isp_t21_af.inc
mutant af_alt af 's/t21_af_res\.fv_alt/0/' tx_isp_t21_af.inc
wait
i=0; while [ $i -lt $n ]; do i=$((i + 1)); cat "$W/r.$i"; grep -q "^$N: mutation [a-z0-9_]* killed (" "$W/r.$i" && k=$((k + 1)); done
[ $k = $n ] && [ $k -gt 0 ] || { echo "$N --mutate: FAILED ($k of $n mutations killed)"; exit 1; }
echo "$N --mutate: $k/$k built mutations killed"
