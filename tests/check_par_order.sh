#!/bin/sh
# check_par_order.sh [DURFILE]: order the check-par items ("kind:name" lines on stdin) longest first.
# DURFILE lines: "<seconds> <name>" (tests/check_durations.txt, made with CHECK_DURATIONS_OUT).  Items listed there
# come first (longest first), all other items follow in their input order.  Every input line is printed exactly once;
# an empty or missing DURFILE keeps the input order.
f=${1:-}
[ -n "$f" ] && [ -s "$f" ] || f=/dev/null
awk -v df="$f" 'FILENAME == df { if ($1 ~ /^[0-9]+(\.[0-9]+)?$/ && NF >= 2) dur[$2] = $1 + 0; next }
	$0 == "" { next }
	{ n = $0; sub(/^[^:]*:/, "", n); if (n in dur) { k++; key[k] = dur[n]; it[k] = $0 } else { u++; rest[u] = $0 } }
	END {
		for (i = 2; i <= k; i++) { v = key[i]; s = it[i]; j = i - 1
			while (j >= 1 && key[j] < v) { key[j + 1] = key[j]; it[j + 1] = it[j]; j-- }
			key[j + 1] = v; it[j + 1] = s }
		for (i = 1; i <= k; i++) print it[i]
		for (i = 1; i <= u; i++) print rest[i]
	}' "$f" -
