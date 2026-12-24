#!/bin/sh
# par_blocks.sh [run.sh]: run the t33_binoracle blocks named on stdin (one per line) T33_BLOCKS_JOBS at a time
# (default: the CPUs this process may use) and print their logs in the input order; one progress line per finished
# block on stderr (openimp #1924).  The 174 blocks of t33_binoracle_blocks need about 13400 s one after the other on
# an idle oracle host (64 blocks were done at the 2400 s target limit of the full oracle run; the longest block is
# about 750 s), i.e. about 850 s with 16 jobs.  Same blocks, same cases, same mutations as the serial loop.  Fails if a
# block fails, if a block log has neither its PASS nor its SKIP line, or if the number of block results differs from
# the number of names.
H=$(cd "$(dirname "$0")" && pwd); RUN=${1:-$H/run.sh}
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
grep . > "$W/list" || { echo "t33_binoracle blocks: FAIL no block names"; exit 1; }
[ "$(sort "$W/list" | uniq -d | wc -l)" = 0 ] || { echo "t33_binoracle blocks: FAIL a block is named twice"; exit 1; }
n=$(nproc 2>/dev/null || echo 2)
J=${T33_BLOCKS_JOBS:-$n}
case $J in ''|*[!0-9]*|0) echo "t33_binoracle blocks: FAIL T33_BLOCKS_JOBS=$J"; exit 1;; esac
# the child environment gets only T33_PB_* names: run.sh and the block confs use RUN, W, H, B, ... themselves
T33_PB_RUN=$RUN T33_PB_W=$W xargs -P "$J" -I{} sh -c 't0=$(date +%s); "$T33_PB_RUN" "$1" > "$T33_PB_W/$1.log" 2>&1; rc=$?; echo $rc > "$T33_PB_W/$1.rc"
		echo "t33_binoracle blocks: $1 rc $rc $(($(date +%s) - t0)) s" >&2' _ {} < "$W/list"
bad=; done=0
while IFS= read -r b; do
	cat "$W/$b.log" 2>/dev/null
	rc=$(cat "$W/$b.rc" 2>/dev/null)
	if [ "$rc" != 0 ]; then bad="$bad $b(rc ${rc:-none})"
	elif ! grep -q "^t33_binoracle $b: \(PASS\|SKIP\)" "$W/$b.log"; then bad="$bad $b(no result line)"
	else done=$((done + 1)); fi
done < "$W/list"
total=$(wc -l < "$W/list")
echo "t33_binoracle blocks: $done of $total blocks passed ($J at a time)"
[ -z "$bad" ] && [ "$done" = "$total" ] || { echo "t33_binoracle blocks: FAIL$bad"; exit 1; }
