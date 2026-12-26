# t30_fixcheck_lib.sh (sourced; openimp #2050 ff.): oracle + compiled-mutant helpers for the T30 fix guards.
#   t30_orc OBJ SPEC [N]       tail line of tools/ko_emu/t33_binoracle.py vendor vs OBJ
#   t30_kill NAME SED SPEC     mutant of driver/t30/tx_isp_t30_recovered.c (sed script), compiled by t30_mutobj.sh;
#                              counts n / k (killed = the oracle mismatches); prints one line
# The caller sets N (script name), H (tests dir), F30 (source), W (temp dir).
n=0; k=0
t30_orc() {
	python3 "$H/../tools/ko_emu/t33_binoracle.py" "$T30_OEM_KO" "$1" "$H/$2.spec" --n "${3:-300}" --faultequal --max-fault-pct 50 2>&1 | tail -1
}
t30_kill() {
	n=$((n + 1))
	sed "$2" "$F30" > "$W/m.c"
	cmp -s "$F30" "$W/m.c" && { echo "$N: mutant $1 not applied"; return; }
	sh "$H/t30_mutobj.sh" "$W/m.c" "$W/m.o" || { echo "$N: mutant $1 does not build (no proof)"; return; }
	out=$(t30_orc "$W/m.o" "$3")
	if echo "$out" | grep -q ' 0 mismatches$'; then echo "$N: mutant $1 SURVIVED ($out)"
	else k=$((k + 1)); echo "$N: mutant $1 killed ($out)"; fi
}
t30_have_oracle() {
	[ -r "${T30_OEM_KO:-}" ] && [ -r "${T30_CORE_O:-}" ] && python3 -c "import unicorn, elftools" 2>/dev/null
}
#   t30_objfn OBJ FN           disassembly (with relocations) of FN in OBJ (mipsel objdump: MIPS_OBJDUMP or thingino-out)
#   t30_kill_obj NAME SED CHECKFN   like t30_kill, but the mutant object is judged by the shell function CHECKFN OBJ
#                              (rc != 0 = killed): binary guards where no oracle sees the effect
t30_objfn() {
	"${OD:-$(ls /mnt/NVMe/git/thingino-out/*/host/bin/mipsel-linux-objdump 2>/dev/null | head -1)}" -dr --no-show-raw-insn \
		--disassemble="$2" "$1" 2>/dev/null | sed -n "/<$2>:/,\$p"
}
t30_kill_obj() {
	n=$((n + 1))
	sed "$2" "$F30" > "$W/m.c"
	cmp -s "$F30" "$W/m.c" && { echo "$N: mutant $1 not applied"; return; }
	sh "$H/t30_mutobj.sh" "$W/m.c" "$W/m.o" || { echo "$N: mutant $1 does not build (no proof)"; return; }
	if $3 "$W/m.o" > /dev/null; then echo "$N: mutant $1 SURVIVED"
	else k=$((k + 1)); echo "$N: mutant $1 killed"; fi
}
#   t30_dev NAME               ERE of the differences from the vendor that docs/BEYOND_VENDOR.md lists for spec bigI_NAME
#   t30_dev_check SPEC ERE     the spec has mismatches and every one of them matches ERE (all are printed and read)
t30_dev() {
	r='return vendor 0 ours (4294967274|4294967284)$'
	case $1 in	# #2063: STREAM_ON (0x3000003) error returns -22 / -12 for 0, undo after a refused source; #2228: one more filp_close
	t30_ncu_fmt) echo "^MISMATCH ncu_pad_event_handle\\(.*, 0x3000003, .*\\): ($r|pointer arg [0-9]+ byte \\+0x18c vendor [0-9a-f]+ ours 00 )" ;;
	t30_ldc_pad) echo "^MISMATCH ldc_pad_event_handle\\(.*, 0x3000003, .*\\): ($r|pointer arg [0-9]+ byte \\+0x7 vendor 04 ours 03 )" ;;
	t30_ldc_init) echo "^MISMATCH ldc_core_ops_init\\(.*\\): calls vendor \\[(.*'filp_open\\(\\)', '__kmalloc\\([^']*\\)', 'printk\\([^']*\\)'), (.*)\\] ours \\[\\1, 'filp_close\\(0x700000\\)', \\2\\]\$" ;;
	esac
}
t30_dev_check() {
	[ -n "$2" ] || return 1
	python3 "$H/../tools/ko_emu/t33_binoracle.py" "$T30_OEM_KO" "$T30_CORE_O" "$H/$1.spec" --n 300 --faultequal --max-fault-pct 50 --show 1000000 > "$W/dev" 2>&1
	all=$(grep -c '^MISMATCH' "$W/dev"); sum=$(sed -n 's/^t33_binoracle: .* cases, \([0-9]*\) mismatches$/\1/p' "$W/dev")
	new=$(grep '^MISMATCH' "$W/dev" | grep -vE "$2")
	[ "${sum:-0}" -gt 0 ] && [ "$all" = "$sum" ] && [ -z "$new" ] || { echo "$1: $all of ${sum:-?} mismatches read; not documented: $(echo "$new" | head -2 | cut -c1-400)"; return 1; }
	echo "$1: $sum documented differences, nothing else"
}
