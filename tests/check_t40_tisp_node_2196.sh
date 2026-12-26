#!/bin/sh
# check_t40_tisp_node_2196.sh [--mutate] [driver/t40]   (openimp #2196)
# T40 /dev/tisp node: create stores the class that destroy removes, the major != 0 path uses a real dev_t (stock 0x188bc / 0x18964).
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); f=${1:-$H/../driver/t40}/tx_isp_t40_recovered.c
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
fn() { awk -v n="$2" 'index($0, n) == 1 && !/;$/ {p=1} p{print} p&&/^}/{exit}' "$1"; }
check() {
	{ fn "$1" 'int32_t tisp_code_create_tuning_node('; fn "$1" 'int32_t tisp_code_destroy_tuning_node('; } > "$W/b.inc"
	${CC:-cc} -O1 -w -DBODY_INC="\"$W/b.inc\"" "$H/t40_tisp_node_2196_host.c" -o "$W/h" || { echo "check_t40_tisp_node_2196: host build failed"; return 2; }
	timeout 10 "$W/h" || return 1
	! fn "$1" 'int32_t tisp_process_init(' | grep -q '__asm__' || { echo "check_t40_tisp_node_2196: tisp_process_init prints section symbols"; return 1; }
}
check "$f" || exit 1
if [ $mut = 1 ]; then
	k=0; n=0
	m() {
		n=$((n + 1)); sed "$1" "$f" > "$W/x.c"; cmp -s "$f" "$W/x.c" && { echo "check_t40_tisp_node_2196: mutant $n changes nothing"; return; }
		check "$W/x.c" > /dev/null 2>&1; [ $? = 1 ] && k=$((k + 1)) || echo "check_t40_tisp_node_2196: mutant $n survived: $1"
	}
	m 's/^    cls = __class_create(/    struct class *dc = __class_create(/; s/^    if (IS_ERR(cls))$/    if (IS_ERR(dc))/; s/^        device_create(cls, /        device_create(dc, /'
	m 's/^        devno = (dev_t)major << T40_DEVNO_MAJOR_SHIFT;/        devno = 0;/'
	m 's/^        major = (uintptr_t)devno >> T40_DEVNO_MAJOR_SHIFT;/        ;/'
	m 's/^    if (IS_ERR(cls))$/    if (0)/'
	[ $k = $n ] || exit 1
	echo "check_t40_tisp_node_2196: $k/$n mutants killed"
fi
echo "check_t40_tisp_node_2196: ok"
