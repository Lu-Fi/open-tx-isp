#!/bin/sh
# check_t40_session_clear_2534.sh [--mutate] [driver/t40]   (Lu-Fi/openimp#2534)
# The AE and gamma sets of an ended application must not reach the next session: the last close of /dev/tx-isp
# calls t40_ae_session_clear(), and that function resets every one of them (host run of the extracted function).
# --mutate: each assignment removed on a copy, and the call removed, have to fail.
mut=0
[ "$1" = "--mutate" ] && { mut=1; shift; }
t=$(cd "$(dirname "$0")" && pwd)
f=${1:-$t/../driver/t40}/tx_isp_t40_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t40]" >&2; exit 2; }
tmp=$(mktemp -d) || exit 2
trap 'rm -rf "$tmp"' EXIT
extract() { awk '/^static void t40_ae_session_clear\(void\)$/{p=1} p{print} p&&/^}/{exit}' "$f"; }
model() { # <inc>
	${CC:-gcc} -std=gnu99 -Wall -Wno-unused-function -DT40_CLEAR_INC="\"$1\"" -o "$tmp/m" "$t/t40_session_clear_2534_host.c" 2>"$tmp/cc" || return 2
	"$tmp/m"
}
call() { # <source>
	b=$(awk '/^static int regtrace_tx_isp_release\(struct inode \*inode, struct file \*file\)$/{p=1} p{print} p&&/^}/{exit}' "$1")
	l=$(echo "$b" | grep -n 'atomic_dec_return(&regtrace_tx_isp_open_count) <= 0' | head -1 | cut -d: -f1)
	c=$(echo "$b" | grep -n '^        t40_session_end();' | head -1 | cut -d: -f1)
	awk '/^static void t40_session_end\(void\)$/{p=1} p{print} p&&/^}/{exit}' "$1" | grep -q '^    t40_ae_session_clear();' || return 1
	[ -n "$l" ] && [ -n "$c" ] && [ "$l" -lt "$c" ]
}
extract > "$tmp/ok.inc"
[ -s "$tmp/ok.inc" ] || { echo "check_t40_session_clear_2534: t40_ae_session_clear not found"; exit 1; }
model "$tmp/ok.inc" || { cat "$tmp/cc"; echo "check_t40_session_clear_2534: model failed"; exit 1; }
call "$f" || { echo "check_t40_session_clear_2534: not called at the last close"; exit 1; }
if [ $mut = 1 ]; then
	n=0
	for l in $(grep -nE '^ {4,8}(t40_[a-z0-9_]*(\[[01]\])? = |regtrace_[a-z0-9_]* = |memset\(|WRITE_ONCE\()' "$tmp/ok.inc" | cut -d: -f1); do
		sed "${l}d" "$tmp/ok.inc" > "$tmp/mut.inc"
		model "$tmp/mut.inc" >/dev/null
		[ $? = 1 ] || { echo "check_t40_session_clear_2534: mutant line $l survived"; exit 1; }
		n=$((n + 1))
	done
	[ $n -ge 21 ] || { echo "check_t40_session_clear_2534: only $n mutants"; exit 1; }
	sed 's/^    t40_ae_session_clear();/    ;/' "$f" > "$tmp/c.c"
	call "$tmp/c.c" && { echo "check_t40_session_clear_2534: removed call not detected"; exit 1; }
	echo "check_t40_session_clear_2534: $((n + 1)) mutants killed"
fi
echo "check_t40_session_clear_2534: ok"
