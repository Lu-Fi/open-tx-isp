#!/bin/sh
# check_t31_bin_flag_2014.sh [--mutate] [driver/t31]   (openimp #2014, B-03 b)
# tisp_init zeroes the day / night banks (tisp_alloc_param_block) before every tiziano_load_parameters.  The flag
# tuning_bin_loaded, which every *_params_refresh tests before it copies the bank, must therefore be cleared at the
# start of the load and set only after the standard bin was read: a later tisp_init whose load fails (bin removed,
# other sensor name) otherwise copies the zeroed bank as tuning.  Source guard on tiziano_load_parameters.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t31}; t=$d/tx_isp_tuning.c; n=check_t31_bin_flag_2014
[ -f "$t" ] || { echo "usage: $0 [--mutate] [driver/t31]" >&2; exit 2; }
if [ $mut = 1 ]; then
	k=0
	for m in '/^static int tiziano_load_parameters(/,/^}/{/^	tuning_bin_loaded = false;$/d}' \
	         '/^static int tiziano_load_parameters(/,/^}/s/^	tuning_bin_loaded = false;$/	tuning_bin_loaded = true;/' \
	         '/^static int tiziano_load_parameters(/,/^}/s/^	ret = tisp_load_single_bin_file(std_bin_path, 0);$/	tuning_bin_loaded = true; ret = tisp_load_single_bin_file(std_bin_path, 0);/'; do
		w=$(mktemp -d); sed "$m" "$t" > "$w/tx_isp_tuning.c"
		cmp -s "$t" "$w/tx_isp_tuning.c" && { echo "$n: mutation did not apply: $m"; rm -rf "$w"; exit 1; }
		if sh "$0" "$w" >/dev/null 2>&1; then echo "$n: mutant not caught: $m"; rm -rf "$w"; exit 1; fi
		rm -rf "$w"; k=$((k + 1))
	done
	echo "$n: $k mutants caught"; exit 0
fi
f=$(awk '/^static int tiziano_load_parameters\(/{on=1} on{print} on&&/^}/{exit}' "$t")
[ -n "$f" ] || { echo "$n: FAIL tiziano_load_parameters not found"; exit 1; }
# order inside the function: clear, then the standard-bin load with its early return, then the only "= true"
echo "$f" | awk '
/tuning_bin_loaded = false;/ { if (load || set) bad = 1; clr++ }
/ret = tisp_load_single_bin_file\(std_bin_path, 0\);/ { if (!clr || set) bad = 1; load++ }
/tuning_bin_loaded = true;/ { if (!load) bad = 1; set++ }
END { exit !(clr == 1 && load == 1 && set == 1 && !bad) }' ||
	{ echo "$n: FAIL tuning_bin_loaded must be cleared before the load and set once after it"; exit 1; }
# the only other place that sets it: the built-in bank (tisp_load_builtin_bank, check_t31_builtin_bank_2014.sh)
[ "$(sed '/^static int tisp_load_builtin_bank(void)$/,/^}/d' "$t" | grep -c 'tuning_bin_loaded = true;')" = 1 ] ||
	{ echo "$n: FAIL tuning_bin_loaded is set outside tiziano_load_parameters"; exit 1; }
echo "$n: OK"
