#!/usr/bin/env python3
"""t21_regw_cases.py SPEC [N] [SEED]: deterministic block states for the T21 register-writer oracles (openimp #539,
worker Z; tools/ko_emu/oracle_t21_regw.py and tests/t21_*_check.sh).  SPEC names a block list in SPECS.  One case
per line: the words of all blocks in SPEC order (small fields and full 32-bit words mixed)."""
import random, sys
SPECS = {
    "adr_params_init": [("param_adr_centre_w_dis_array", 31), ("param_adr_map_kneepoint_array", 23),
                        ("param_adr_weight_20_lut_array", 32), ("param_adr_weight_02_lut_array", 32),
                        ("param_adr_weight_12_lut_array", 32), ("param_adr_weight_22_lut_array", 32),
                        ("param_adr_weight_21_lut_array", 32), ("param_adr_min_kneepoint_array", 23),
                        ("param_adr_coc_kneepoint_array", 21), ("param_adr_ct_par_array", 8),
                        ("param_adr_stat_block_hist_diff_array", 4)],
}

def cases(spec, n, seed):
    rnd = random.Random(seed)
    for _ in range(n):
        yield {k: [rnd.choice([rnd.randrange(0, 16), rnd.randrange(0, 256), rnd.randrange(0, 65536), rnd.getrandbits(32)])
                   for _ in range(l)] for k, l in SPECS[spec]}

if __name__ == "__main__":
    spec = sys.argv[1]; n = int(sys.argv[2]) if len(sys.argv) > 2 else 1000; seed = int(sys.argv[3]) if len(sys.argv) > 3 else 539
    for st in cases(spec, n, seed):
        print(" ".join(str(x) for k, l in SPECS[spec] for x in st[k]))
