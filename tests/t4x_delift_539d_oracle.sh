#!/bin/sh
# t4x_delift_539d_oracle.sh: openimp #539 (+ the vic_mdma_enable stack-argument fix) in Unicorn, vendor vs ours:
#   T40 isp_mbus_to_bayer   exhaustive (tools/ko_emu/oracle_mbus_to_bayer.py)
#   T40 ispvic_frame_channel_s_stream  random states (tools/ko_emu/oracle_t40_vic_s_stream.py); 5 input mutants must fail
#   T40 ispcore_video_s_stream early exit (#1661): -1 for a core that is not initialised (oracle_t40_core_s_stream_state.py)
#   T41 isp_mbus_to_bayer   exhaustive (0x520c..0x5213 rejected like the vendor since openimp #1668)
#   T41 vic_mdma_enable     random states (tools/ko_emu/oracle_t41_mdma_enable.py); 4 input mutants must fail
# Needs T40_OEM_KO + T40_RECOVERED_O and/or T41_OEM_KO + T41_RECOVERED_O (objects of this tree, Kbuild flags) and
# python3 unicorn + pyelftools, else SKIP per SoC.
H=$(cd "$(dirname "$0")" && pwd); K=$H/../tools/ko_emu; rc=0
# readable since #539 (2026-12-22): signed state test and a literal -1 after the unlock
grep -A3 'if (\*(int32_t \*)(core + (req\[1\] + 74) \* 4) < 3) {' "$H/../driver/t40/tx_isp_t40_recovered.c" | grep -q '^        return -1;' ||
	{ echo "t4x_delift_539d_oracle: FAIL (T40 ispcore_video_s_stream early exit must compare signed and return -1, #1661)"; exit 1; }
grep -q 'buf_num, uint32_t buf_phys, uint32_t fmt_arg)$' "$H/../driver/t41/tx_isp_t41_recovered.c" ||
	{ echo "t4x_delift_539d_oracle: FAIL (T41 vic_mdma_enable must take its buffer count / address / format arguments)"; exit 1; }
if ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "t4x_delift_539d_oracle: source ok, oracle SKIP (python3 unicorn+pyelftools missing)"; [ -z "${T40_ORACLE_STRICT:-}" ] || exit 1; exit 0
fi
if [ -r "${T40_OEM_KO:-}" ] && [ -r "${T40_RECOVERED_O:-}" ]; then
	python3 "$K/oracle_mbus_to_bayer.py" "$T40_OEM_KO" "$T40_RECOVERED_O" || rc=1
	python3 "$K/oracle_t40_vic_s_stream.py" "$T40_OEM_KO" "$T40_RECOVERED_O" --n "${N:-1500}" || rc=1
	python3 "$K/oracle_t40_core_s_stream_state.py" "$T40_OEM_KO" "$T40_RECOVERED_O" || rc=1
	for m in 1 2 3 4 5; do
		python3 "$K/oracle_t40_vic_s_stream.py" "$T40_OEM_KO" "$T40_RECOVERED_O" --n 200 --mutate $m >/dev/null 2>&1 &&
			{ echo "t4x_delift_539d_oracle: T40 s_stream mutant $m survived"; rc=1; }
	done
else
	echo "t4x_delift_539d_oracle: T40 SKIP (T40_OEM_KO / T40_RECOVERED_O)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1
fi
if [ -r "${T41_OEM_KO:-}" ] && [ -r "${T41_RECOVERED_O:-}" ]; then
	python3 "$K/oracle_mbus_to_bayer.py" "$T41_OEM_KO" "$T41_RECOVERED_O" || rc=1
	python3 "$K/oracle_t41_mdma_enable.py" "$T41_OEM_KO" "$T41_RECOVERED_O" --n "${N:-2000}" || rc=1
	for m in 1 2 3 4; do
		python3 "$K/oracle_t41_mdma_enable.py" "$T41_OEM_KO" "$T41_RECOVERED_O" --n 200 --mutate $m >/dev/null 2>&1 &&
			{ echo "t4x_delift_539d_oracle: T41 mdma mutant $m survived"; rc=1; }
	done
else
	echo "t4x_delift_539d_oracle: T41 SKIP (T41_OEM_KO / T41_RECOVERED_O)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1
fi
[ $rc = 0 ] && echo "t4x_delift_539d_oracle: ok" || echo "t4x_delift_539d_oracle: FAIL"
exit $rc
