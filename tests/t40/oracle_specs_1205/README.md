Hand specs for tools/ko_emu/t33_binoracle.py (openimp #1191 #1192): vendor tx-isp-t40.ko vs our tx_isp_t40_recovered.o.
`python3 tools/ko_emu/t33_binoracle.py <vendor ko> <our .o> <spec> --n 200 --faultequal`
2026-12-05: fixed = 200/0 for both (next before the fix: mismatch); one mutant each killed.
The link_stream spec has no subdev with a link_stream op (none exists in stock or open), so it covers the copy/skip paths.
