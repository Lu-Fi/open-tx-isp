#!/bin/sh
# check_t40_msca_off_image_2576.sh [--mutate] [driver/t40]   (openimp #2576)
# T40: every scaler output, on or off, is programmed with the window its ratio and scale bits belong to.  An output that
# was off got the whole picture with the ratio of its zoom window; restarts of channel 1 with AutoZoom then froze the SoC.
# Runs the driver's cfg program and its command list on a register model.  --mutate: every mutant must fail.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); f=${1:-$H/../driver/t40}/tx_isp_t40_recovered.c; N=check_t40_msca_off_image_2576
[ -r "$f" ] || { echo "$N: $f not readable"; exit 1; }
t=$(mktemp -d) || exit 1; trap 'rm -rf "$t"' EXIT
# the definition (not the prototype) that starts with the line $2
fn() { awk -v h="$2" '!p&&index($0,h)==1{b="";p=1} p==1{b=b $0 "\n"; if(/;$/){p=0} else if(/^\{/){p=2; printf "%s",b; next}} p==2{print} p==2&&/^}/{exit}' "$1"; }
run() { # source: 0 = passes
	{
		fn "$1" 'static uint32_t regtrace_msca_ratio(uint32_t source'
		fn "$1" 'static int regtrace_t40_msca_shadow_pair('
		fn "$1" 'static int regtrace_t40_msca_shadow_fifo_program('
		fn "$1" 'static int regtrace_t40_msca_cfg_program('
	} > "$t/fn.inc"
	${CC:-cc} -std=gnu11 -Wall -Wno-unused -DFN_FILE="\"$t/fn.inc\"" -o "$t/h" "$H/t40_msca_off_image_2576_host.c" > "$t/cc.log" 2>&1 || { echo "$N: host build failed"; grep -m5 error "$t/cc.log"; return 1; }
	timeout 20 "$t/h" > "$t/out" 2>&1 || { head -4 "$t/out"; return 1; }
}
run "$f" || exit 1
echo "$N: ok"
[ $mut = 1 ] || exit 0
k=0
while read -r m; do
	sed "$m" "$f" > "$t/m.c"
	! cmp -s "$t/m.c" "$f" || { echo "$N: mutation does not apply: $m"; exit 1; }
	if run "$t/m.c" > /dev/null; then echo "$N: mutation survived: $m"; exit 1; fi
	k=$((k + 1))
done <<'EOF'
s/regtrace_core_write(0x160a0U + ch \* 8U, (source_left << 16) | source_top)/regtrace_core_write(0x160a0U + ch * 8U, active ? (source_left << 16) | source_top : 0)/
s/regtrace_core_write(0x160a4U + ch \* 8U, (source_width << 16) | source_height)/regtrace_core_write(0x160a4U + ch * 8U, active ? (source_width << 16) | source_height : (full_width << 16) | full_height)/
s/^        ret = regtrace_t40_msca_shadow_pair((source_left << 16) | source_top,/        ret = regtrace_t40_msca_shadow_pair(active ? (source_left << 16) | source_top : 0,/
s/^        ret = regtrace_t40_msca_shadow_pair((source_width << 16) | source_height,/        ret = regtrace_t40_msca_shadow_pair(active ? (source_width << 16) | source_height : (full_width << 16) | full_height,/
s/^        if (source_width > crop_width)$/        if (active \&\& source_width > crop_width)/
s/^        if (source_height > crop_height)$/        if (active \&\& source_height > crop_height)/
EOF
echo "$N: $k mutants die"
