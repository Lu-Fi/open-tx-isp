#!/bin/sh
# check_t21_ram_budget.sh <tx-isp-t21.ko> <readelf>   (openimp #2505)
#
# RAM the loaded module keeps (every SHF_ALLOC section but .modinfo and .init*, which the loader frees): at most 647000
# bytes (642783 on 2026-12-27; stock 615741 by the same sum, the rest are functions stock does not have).  A jump of some 10 KB
# is mostly data that only dead functions use: see docs/SIZE.md.  Exit 0 = ok, 1 = too big, 2 = usage.
[ $# -eq 2 ] && [ -f "$1" ] || { echo "usage: $0 <module.ko> <readelf>" >&2; exit 2; }
MAX=647000
sum=0
for h in $("$2" -SW "$1" | sed 's/^ *\[ *[0-9]*\] *//' | awk '$2 ~ /^(PROGBITS|NOBITS|NOTE|MIPS_)/ && $7 ~ /A/ && $1 != ".modinfo" && $1 !~ /^\.init/ { print $5 }'); do
	sum=$((sum + 0x$h))
done
[ "$sum" -gt 100000 ] || { echo "check_t21_ram_budget: no section sizes read from $1"; exit 2; }
if [ "$sum" -gt "$MAX" ]; then
	echo "check_t21_ram_budget: $(basename "$1") keeps $sum bytes, the limit is $MAX"
	exit 1
fi
echo "check_t21_ram_budget: ok ($sum bytes kept, limit $MAX)"
