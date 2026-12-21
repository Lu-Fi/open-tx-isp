#!/bin/sh
# xsoc_hue_oracle.sh <t10|t20|t30|t32|t33|t40|t41> [mutate]: BCSH hue of one SoC against the vendor module in Unicorn
# (tools/ko_emu/oracle_xsoc_hue.py; openimp #1623/#1624 class: random hue, not the neutral one).  Inputs: <SOC>_OEM_KO
# (T20: T20FW_VENDOR_KO), a mipsel gcc (T40_CC / T33_CC), python3 unicorn+pyelftools; t10/t20 build tests/t20_fw
# (needs the external/ingenic-sdk submodule), t30 needs a built driver/t30/tx_isp_t30_recovered.o; else SKIP (strict: T40_ORACLE_STRICT=1).
# "mutate" builds a deliberately wrong wrapper (t32/t40/t41) and must report mismatches.
H=$(cd "$(dirname "$0")" && pwd); R=$H/..; soc=$1; mut=$2
skip() { echo "xsoc_hue_oracle $soc: SKIP ($1)"; [ -z "${T40_ORACLE_STRICT:-}" ] || exit 1; exit 0; }
CC=${T40_CC:-${T33_CC:-}}
case $soc in
t10) KO=${T10_OEM_KO:-} ;; t20) KO=${T20FW_VENDOR_KO:-${T20_OEM_KO:-}} ;; t30) KO=${T30_OEM_KO:-} ;; t32) KO=${T32_OEM_KO:-} ;;
t33) KO=${T33_OEM_KO:-} ;; t40) KO=${T40_OEM_KO:-} ;; t41) KO=${T41_OEM_KO:-} ;; *) echo "usage: $0 t10|t20|t30|t32|t33|t40|t41 [mutate]"; exit 2 ;;
esac
[ -r "$KO" ] || skip "vendor ko missing"
[ -x "$CC" ] || [ "$soc" = t30 ] || skip "mipsel gcc (T40_CC) missing"
python3 -c 'import unicorn, elftools' 2>/dev/null || skip "python3 unicorn+pyelftools missing"
W=$(mktemp -d "${TMPDIR:-/tmp}/xsoc_hue.XXXXXX"); trap 'rm -rf "$W"' EXIT
O=$H/../tools/ko_emu/oracle_xsoc_hue.py; N=${N:-1000}
# the t20_fw flags plus -mlong-calls: ko_emu stubs live outside the jal segment
LONG="-march=mips32 -mabi=32 -msoft-float -G 0 -mno-abicalls -fno-pic -mlong-calls -mno-check-zero-division -ffreestanding -fno-strict-aliasing -fno-common -fno-delete-null-pointer-checks -fno-strict-overflow -fconserve-stack -fomit-frame-pointer -std=gnu99 -w"
bld() { sh "$H/t33_binoracle/build_emu.sh" "$CC" "$1" "$W/w.o" "$2" || { echo "xsoc_hue_oracle $soc: FAIL build"; exit 1; }; }
case $soc in
t10 | t20)
	[ -d "$R/external/ingenic-sdk/3.10.14/isp/t20" ] || skip "external/ingenic-sdk submodule missing"
	make -s -C "$H/t20_fw" OUT="$W/fw" T20FW_MIPS_CC="$CC" MIPS_FLAGS="$LONG" "$W/fw/mips-ours-O0.o" >"$W/b.log" 2>&1 || { tail -5 "$W/b.log"; echo "xsoc_hue_oracle $soc: FAIL build"; exit 1; }
	python3 "$O" mchs "$KO" "$W/fw/mips-ours-O0.o" ;;
t30)
	OPEN=${T30_OPEN_O:-$R/driver/t30/tx_isp_t30_recovered.o}; [ -r "$OPEN" ] || skip "build the T30 module first (SOC=t30 ./build_local.sh)"
	python3 "$O" mchs "$KO" "$OPEN" ;;
t32 | t33)
	src=$H/xsoc_hue/t32_hue_wrap.c
	[ -z "$mut" ] || { sed 's/t32_bcsh_hue(h,/t32_bcsh_hue(h < 64 ? 128 - h : h,/' "$src" >"$W/m.c"; src=$W/m.c; }
	bld "$src" "$R/driver/t32"; python3 "$O" t32 "$KO" "$W/w.o" "$N" ;;
t41)
	src=$H/xsoc_hue/t41_h_wrap.c
	[ -z "$mut" ] || { sed 's/if (hue < 128) sin_v/if (hue < 64) sin_v/' "$src" >"$W/m.c"; src=$W/m.c; }
	bld "$src" "$R/driver/t41"; python3 "$O" t41 "$KO" "$W/w.o" "$N" ;;
t40)
	src=$H/xsoc_hue/t40_r_wrap.c
	[ -z "$mut" ] || { sed 's/if ((int32_t)v < 0)/if (0)/' "$src" >"$W/m.c"; src=$W/m.c; }
	bld "$src" "$R/driver/t40"; python3 "$O" t40 "$KO" "$W/w.o" "$N" ;;
esac
rc=$?
if [ -n "$mut" ]; then
	[ $rc -ne 0 ] && { echo "xsoc_hue_oracle $soc: mutant detected"; exit 0; }
	echo "xsoc_hue_oracle $soc: FAIL mutant not detected"; exit 1
fi
[ $rc -eq 0 ] && { echo "xsoc_hue_oracle $soc: ok"; exit 0; }
echo "xsoc_hue_oracle $soc: FAIL"; exit 1
