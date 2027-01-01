#!/bin/sh
# T23: the integration time limit survives a day / night switch and a stream start (openimp #2739).  --mutate: mutants die.
cd "$(dirname "$0")" || exit 2
N=t23_dn_it_limit
T=$(mktemp -d) || exit 2; trap 'rm -rf $T' EXIT
D=${T23_DIR:-../driver/t23}; S=$D/tx_isp_t23_ae_oem.inc; G=$D/tx_isp_t23_ae_oem_glue.inc
run() {	# <ae_oem.inc> <glue.inc>: 0 pass, 1 fail, 3 no build
	{	grep '^static uint8_t oem_' "$1"
		echo 'static const struct lift_va { uint32_t va, size; uintptr_t ours; } lift_vamap[] = {'
		awk '/ lift_vamap\[\] = \{$/{p=1;next} p&&/^};/{exit} p&&/oem_/&&!/oem_(rodata|str|IspAeStatic)/' "$1" | sed 's/(uint32_t)//'; echo '};'
		awk '/^static uint32_t lift_xlate\(/{p=1} p{print} p&&/^}/{exit}' "$1"
		grep -E '^#define (LIFT_XLATE|T23_AE_WORDS)\(|^#define T23_AE_DN_' "$1"
		awk '/^struct la_ae_dn_/{p=1} p{print} /^}/{p=0}' "$1"
		grep '^static uint32_t t23_ae_bin_it' "$1"
		for f in t23_ae_keep_it_limit LA_tiziano_ae_init_exp_th LA_tiziano_ae_dn_params_refresh; do
			awk -v f="$f" '$0 == "static noinline uint64_t" {h=1; next} index($0, f "(") && !/;/ && (h || /^static/) {p=1; if (h) print "static uint64_t"}
				{h=0} p{print} p&&/^}/{exit}' "$1"; done; } > $T/x.h
	awk '/^\tif \(!ret && !resume && regtrace_t23_sensor_fps_request\) \{$/{p=1} p{print} p&&/^\t}$/{exit}' "$2" > $T/start.h
	gcc -O1 -std=gnu99 -w -no-pie -I$T -o $T/h t23_dn_it_limit.c 2> $T/cc.log || { head -5 $T/cc.log; return 3; }
	timeout 20 $T/h
}
run "$S" "$G" > $T/out; r=$?; cat $T/out
[ $r = 0 ] || { echo "$N: FAIL"; exit 1; }
[ "$1" = --mutate ] || { echo "$N: OK"; exit 0; }
n=0
m() {	# <s|g> <sed>
	cp "$S" $T/s.inc; cp "$G" $T/g.inc
	sed "$2" $T/$1.inc > $T/m; cmp -s $T/$1.inc $T/m && { echo "$N: mutation does not apply: $2"; exit 1; }
	mv $T/m $T/$1.inc; run $T/s.inc $T/g.inc > $T/out 2>&1; r=$?; [ $r = 1 ] || { echo "$N: mutant not caught (rc $r): $2"; exit 1; }; n=$((n + 1))
}
m s 's/^\tt23_ae_keep_it_limit(it_limit);$//'
m s 's/^\tif (it_limit == t23_ae_bin_it)$/\tif (0)/'
m s 's/^\tt23_ae_bin_it = r_v1;$//'
m s 's/^\tif (limit > max)$/\tif (0)/'
m s 's/^\tif (!limit)$/\tif (0)/'
m s 's/^\tT23_AE_WORDS(oem_ae_exp_th)\[0\] = limit;$//'
m s 's/^\tT23_AE_WORDS(oem_tisp_ae_ctrls)\[7\] = limit;$//'
m g 's/^\tif (!ret \&\& !resume \&\& regtrace_t23_sensor_fps_request) {$/\tif (0) {/'
m g 's/^\t\tT23_AE_WORDS(oem_tisp_ae_ctrls)\[23\] = T23_AE_WORDS(oem_sensor_ctrl)\[21\];$//'
echo "$N: OK, $n mutants caught"
