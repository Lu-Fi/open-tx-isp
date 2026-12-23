#!/bin/bash
# openimp #1173 stage 3: the T23 fast-start lifts (zbuffer_user_mask, zeratul_ignore_first_time) vs the vendor
# T23 Zeratul SDK ISP lib object libt23-firmware.o (from kernel/arch/mips/xburst/lib/isp-t23/libtxisp-t23.hex,
# md5 in T23_ZRT_MD5 below) in Unicorn (tools/ko_emu/t33_binoracle.py).  Needs T23_ZRT_O (vendor object, local
# only) and T23_VFP_OBJ (driver/t23/tx-isp-t23.o of a built module), else SKIP.
HERE=$(cd "$(dirname "$0")" && pwd); PY=$HERE/../tools/ko_emu/t33_binoracle.py
O=${T23_ZRT_O:-}; OBJ=${T23_VFP_OBJ:-$HERE/../driver/t23/tx-isp-t23.o}
if [ ! -r "$O" ] || [ ! -r "$OBJ" ] || ! python3 -c 'import unicorn, elftools' 2>/dev/null; then
	echo "t23_zrt_oracle: SKIP (T23_ZRT_O / T23_VFP_OBJ / unicorn missing)"
	[ -z "$T40_ORACLE_STRICT" ] || exit 1; exit 0
fi
fail=0
for s in "$HERE"/t23_zrt_oracle/*.spec; do
	out=$(python3 "$PY" "$O" "$OBJ" "$s" --n 400 --faultequal --max-fault-pct 50 --max-insns 100000 2>&1); rc=$?
	if [ $rc -ne 0 ]; then
		echo "t23_zrt_oracle: FAIL $(basename "$s")"; echo "$out" | grep -v '^ ' | head -5; fail=1
	fi
done
[ $fail -eq 0 ] && echo "t23_zrt_oracle: OK ($(ls "$HERE"/t23_zrt_oracle/*.spec | wc -l) functions)"
exit $fail
