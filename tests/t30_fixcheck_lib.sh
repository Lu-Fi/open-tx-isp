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
