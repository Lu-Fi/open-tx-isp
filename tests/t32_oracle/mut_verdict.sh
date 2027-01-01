# sourced by run.sh and mut_verdict_selftest.sh.  A time limit is no verdict (openimp #2677):
# a mutant that hit the limit while it ran beside other tests is run again alone with a larger limit.
# mut_run LIMIT BIN : prints the exit code of BIN ended by LIMIT seconds (124 = limit)
mut_run() {
	T32_IQ_DIR="${T32_IQ_DIR:-}" T40_ORACLE_STRICT=0 timeout "$1" "$2" >/dev/null 2>&1 && echo 0 || echo $?
}
# mut_settle DIR TBIG : DIR/N.slow (line 1 = binary, line 2 = mutation) were cut off by the time limit;
# run each one alone with TBIG: exit 0 = NOT detected (DIR/N.msg); still 124 alone = really does not end
# (crash-only list, DIR/N.crash); other codes are detections as in run.sh
mut_settle() {
	for f in "$1"/*.slow; do
		[ -e "$f" ] || continue
		n=$(basename "$f" .slow); b=$(sed -n 1p "$f"); x=$(sed -n 2p "$f")
		r=$(mut_run "$2" "$b")
		if [ "$r" = 0 ]; then
			echo "${NAME:-oracle}: mutation NOT detected (first run hit the time limit, alone it exits 0): $x" > "$1/$n.msg"
		elif [ "$r" = 124 ]; then
			echo "${NAME:-oracle}: mutant $n does not end within $2 s even alone (rc 124): $x" > "$1/$n.crash"
		elif [ "$r" -ge 128 ] && [ "$r" != 132 ] && [ "$r" != 134 ] && [ "$r" != 135 ] && [ "$r" != 136 ] && [ "$r" != 139 ]; then
			echo "${NAME:-oracle}: mutant $n detected only by a crash (rc $r): $x" > "$1/$n.crash"
		fi
		rm -f "$f"
	done
}
