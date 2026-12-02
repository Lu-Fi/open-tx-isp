#!/bin/bash
# awb_replay_t31.sh [awb_replay_t31.py options]: AWB study (#1133) host replay, stock T31 vs every AWB study mode.
# Builds driver/t31/tx_isp_tuning.c + tx_isp_t31_awb_gwfb.c of THIS tree for mipsel (T31_KCC = compile template as
# deepcode/soc/t31.cc), links them -r and runs tools/ko_emu/awb_replay_t31.py against T31_OEM_KO on T31_BIN.
#   T31_OEM_KO=... T31_BIN=.../sc4336p-t31.bin T31_KCC=... tools/awb_replay_t31.sh --out /path/out [--rec awbrec.txt]
ROOT=$(cd "$(dirname "$0")/.." && pwd); KO=${T31_OEM_KO:?T31_OEM_KO}; BIN=${T31_BIN:?T31_BIN}; . "${T31_KCC:?T31_KCC}"
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
for b in tx_isp_tuning tx_isp_t31_awb_gwfb; do
	cc=${CC//@WT@/$ROOT}; cc=${cc//@BASE@/$b}
	( cd "$KDIR" && PATH=$HOSTBIN:$PATH eval "$cc -ffunction-sections -w -c -o $W/$b.o $ROOT/driver/t31/$b.c" ) > "$W/$b.log" 2>&1 \
		|| { tail -5 "$W/$b.log"; echo "awb_replay_t31: build $b failed"; exit 2; }
done
"$HOSTBIN/mipsel-linux-ld" -r -o "$W/our.o" "$W/tx_isp_tuning.o" "$W/tx_isp_t31_awb_gwfb.o" || exit 2
${TASKSET:-taskset -c 4-15 nice -n 19} python3 "$ROOT/tools/ko_emu/awb_replay_t31.py" "$KO" "$W/our.o" "$BIN" "$@"
