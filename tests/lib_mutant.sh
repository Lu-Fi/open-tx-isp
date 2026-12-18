# lib_mutant.sh - shared helpers for --mutate guards (sourced with . "$(dirname "$0")/lib_mutant.sh")
# A sed mutant whose pattern no longer matches (code renamed, multi-line pattern on a line editor) is an identical copy:
# it passes the oracle and "survives" or is silently skipped. These helpers turn that into a hard error (rc 2).
# mut_sed EXPR SRC DST    DST = sed EXPR SRC; rc 2 + message if DST is identical to SRC
# mut_sed_i EXPR FILE...  same in place (error if no FILE changed)
# mut_stale_msg is printed to stderr: "mutant pattern stale (matches nothing): <expr>"
mut_sed() {
	sed "$1" "$2" > "$3" || return 1
	if cmp -s "$2" "$3"; then echo "mutant pattern stale (matches nothing): $1" >&2; return 2; fi
}
mut_sed_i() {
	_e=$1; shift; _ch=0
	for _f in "$@"; do
		cp "$_f" "$_f.mutorig" || return 1
		sed -i "$_e" "$_f" || { mv "$_f.mutorig" "$_f"; return 1; }
		cmp -s "$_f.mutorig" "$_f" || _ch=1
		rm -f "$_f.mutorig"
	done
	[ $_ch = 1 ] || { echo "mutant pattern stale (matches nothing): $_e" >&2; return 2; }
}
