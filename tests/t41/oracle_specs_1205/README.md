Hand specs for tools/ko_emu/t33_binoracle.py (openimp #1208 #1209 #1181): vendor tx-isp-t41.ko vs our
tx_isp_t41_recovered.o (built by audit/delift oracle-check-soc.sh / deepcode check-soc.sh).
`python3 tools/ko_emu/t33_binoracle.py <vendor ko> <our .o> <spec> --n 300 --faultequal`
Result 2026-12-05: next before the fix = mismatch for all four; fixed = 300/0 for af_param_array_get,
irsca_write_reg, irsca_para_calc; msca_scaling_algorithm 300/0 with the staged 0xf002c base replaced by the
read-back (the only intended difference, #1180); one mutant per function killed.
Also usable with oracle_auto.py --hand <this dir>.
