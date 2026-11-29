#!/bin/sh
# T31 large-function de-lift host equivalences (openimp #539): old verbatim block vs new helper, exhaustive on the domain.
# Needs only cc.  new block is extracted from driver/t31/tx_isp_vic.c (BEGIN/END markers + the classifier above it).
d=$(cd "$(dirname "$0")" && pwd); w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
f=$d/../driver/t31/tx_isp_vic.c
sed -n '/^enum vic_dvp_class/,/^\/\* END vic_dvp_input_fmt/p' "$f" | sed 's/\bbool\b/int/' > "$w/vic_dvp_new.inc"
cp "$d/t31_large/vic_dvp_old.inc" "$w/"
cc -O1 -I"$w" -o "$w/t" "$d/t31_large/vic_dvp_fmt_host.c" || exit 1
"$w/t" || exit 1
# --- ispcore_slake_module subdev chain
f=$d/../driver/t31/tx_isp_core.c
sed -n '/^\/\* BEGIN ispcore_slake_subdev/,/^\/\* END ispcore_slake_subdev/p' "$f" > "$w/slake_new.inc"
sed -n '/^            \/\* Slake CSI, VIC, FS, Core/,/All subdev slake operations completed/p' "$f" > "$w/slake_new_call.inc"
cp "$d/t31_large/slake_old.inc" "$w/"
cc -O1 -I"$w" -o "$w/s" "$d/t31_large/slake_host.c" || exit 1
"$w/s" || exit 1
