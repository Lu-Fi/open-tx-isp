#!/bin/sh
# skip_detect.sh FILE: exit 0 if FILE (the output of one check item) holds skip text,
# i.e. the item did not really run; else exit 1.  One shared pattern for `make check`,
# `make check-par` and check_par_one.sh (openimp #1831).  A skip is never a pass.
# skip_detect.sh --pattern prints the pattern (for other tools).
SKIP_RE='(^|[^A-Za-z0-9_])SKIP( \(|:)|comparison skipped|^ORACLE-SKIP '
if [ "$1" = --pattern ]; then printf '%s\n' "$SKIP_RE"; exit 0; fi
[ -r "$1" ] || { echo "skip_detect.sh: cannot read '$1'" >&2; exit 2; }
grep -Eq -- "$SKIP_RE" "$1"
