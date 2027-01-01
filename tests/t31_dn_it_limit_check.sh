#!/bin/sh
# T31: the integration time limit survives a day / night switch (beyond stock).  --mutate: mutants die.
cd "$(dirname "$0")" || exit 2
N=t31_dn_it_limit
T=$(mktemp -d) || exit 2; trap 'rm -rf $T' EXIT
S=${T31_SRC:-../driver/t31/tx_isp_tuning.c}
run() {	# <source>: 0 pass, 1 fail, 3 no build
	: > $T/x.h; for f in t31_ae_keep_it_limit tiziano_ae_init_exp_th tiziano_ae_dn_params_refresh; do
		[ $f = tiziano_ae_init_exp_th ] && grep '^static uint32_t t31_ae_bin_it;' "$1" >> $T/x.h
		awk -v f="$f" '$0 ~ "^(static )?(int|void) " f "\\(" && !/;/ {p=1} p{print} p&&/^}/{exit}' "$1" >> $T/x.h; done
	gcc -O1 -std=gnu99 -w -I$T -o $T/h t31_dn_it_limit.c 2> $T/cc.log || { head -5 $T/cc.log; return 3; }
	timeout 20 $T/h
}
run "$S" > $T/out; r=$?; cat $T/out
[ $r = 0 ] || { echo "$N: FAIL"; exit 1; }
[ "$1" = --mutate ] || { echo "$N: OK"; exit 0; }
n=0
m() {
	sed "$1" "$S" > $T/m.c; cmp -s "$S" $T/m.c && { echo "$N: mutation does not apply: $1"; exit 1; }
	run $T/m.c > $T/out 2>&1; r=$?; [ $r = 1 ] || { echo "$N: mutant not caught (rc $r): $1"; exit 1; }; n=$((n + 1))
}
m 's/^\tt31_ae_keep_it_limit(it_limit);$//'
m 's/== t31_ae_bin_it ? 0 : tisp_ae_ctrls\[7\]/== 0 ? 0 : tisp_ae_ctrls[7]/'
m 's/^\tif (limit > tisp_sensor_ctrl.max_integration_time)$/\tif (0)/'
m 's/^\tif (!limit)$/\tif (0)/'
m 's/^\tae_exp_th.data\[0\] = limit;$//'
m 's/^\ttisp_ae_ctrls\[7\] = limit;$//'
m 's/^    t31_ae_bin_it = ae_exp_th.data\[0\];$//'
echo "$N: OK, $n mutants caught"
