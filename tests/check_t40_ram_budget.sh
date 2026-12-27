#!/bin/sh
# check_t40_ram_budget.sh <tx-isp-t40.ko> <readelf>   (openimp #2505)
#
# What the kernel loads of the module (every SHF_ALLOC section but .modinfo, which the loader frees) must stay at or
# below the stock module: 759977 bytes (tx-isp-t40.ko b311092b, same sum).  Exit 0 = ok, 1 = too big, 2 = usage.
[ $# -eq 2 ] && [ -f "$1" ] || { echo "usage: $0 <module.ko> <readelf>" >&2; exit 2; }
MAX=759977
sum=0
for h in $("$2" -SW "$1" | sed 's/^ *\[ *[0-9]*\] *//' | awk '$2 ~ /^(PROGBITS|NOBITS|NOTE|MIPS_)/ && $7 ~ /A/ && $1 != ".modinfo" { print $5 }'); do
	sum=$((sum + 0x$h))
done
[ "$sum" -gt 100000 ] || { echo "check_t40_ram_budget: no section sizes read from $1"; exit 2; }
if [ "$sum" -gt "$MAX" ]; then
	echo "check_t40_ram_budget: $(basename "$1") loads $sum bytes, the stock module $MAX"
	exit 1
fi
echo "check_t40_ram_budget: ok ($sum bytes loaded, stock $MAX)"
