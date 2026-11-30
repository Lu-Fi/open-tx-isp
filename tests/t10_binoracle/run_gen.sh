#!/bin/sh
# run_gen.sh gen10|gen20 [jobs]: run every generated block (tests/t10_binoracle/<dir>/*.conf, written by tools/ko_emu/oracle_specgen.py,
# openimp #539 step 5) through run.sh in parallel; gen10 against T10_OEM_KO, gen20 against T20_OEM_KO.  One summary line; exit 1 if a block fails.
H=$(cd "$(dirname "$0")" && pwd); D=$1; J=${2:-${GEN_JOBS:-4}}
[ -d "$H/$D" ] || { echo "usage: run_gen.sh gen10|gen20 [jobs]"; exit 2; }
case $D in gen20) KO=${T20_OEM_KO:-};; *) KO=${T10_OEM_KO:-};; esac
if [ ! -r "$KO" ]; then echo "t10_binoracle $D: SKIP (vendor ko not set)"; [ -z "$T40_ORACLE_STRICT" ] || exit 1; exit 0; fi
L=$(mktemp -d); trap 'rm -rf "$L"' EXIT
export T10_OEM_KO=$KO N=${N:-500} MUT_N=${MUT_N:-200}
ls "$H/$D"/*.conf | sed 's|.*/||; s|\.conf$||' | xargs -P "$J" -I{} sh -c 'sh "$0/run.sh" "$1/{}" > "$2/{}.log" 2>&1 || echo FAIL > "$2/{}.fail"' "$H" "$D" "$L"
n=$(ls "$H/$D"/*.conf | wc -l); f=$(ls "$L"/*.fail 2>/dev/null | wc -l)
echo "t10_binoracle $D: $n blocks, $f failed"
for x in "$L"/*.fail; do [ -e "$x" ] && { b=$(basename "$x" .fail); echo "FAILED $b: $(tail -2 "$L/$b.log" | tr '\n' ' ')"; }; done
[ "$f" = 0 ]
