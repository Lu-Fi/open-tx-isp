#!/bin/sh
# check_t21_probes_539.sh [--mutate]   (openimp #539: T21 probe functions of the de-lift chain against the stock ko)
#  - tx_isp_core_probe, tx_isp_fs_probe, tx_isp_vic_probe: return value, call log, device and channel blocks equal stock
#    (tx-isp-t21.ko 0x338a8 / 0x798c / 0xc38), specs tests/t21probe_{core,fs,vic}.spec
#  - tx_isp_fs_probe with a failing misc registration: everything is released (beyond vendor, oracle_t21_cov_539.py)
#  - tx_isp_fs_platform_device_platform_release: empty.  A pinned compare (normcmp.py) also counts .init.text under this
#    name; our init_module is proven by t21_relocdata_539_check.sh (oracle_t21_relocdata.py --all).
# --mutate: every single-instruction mutant inside the three probes must fail (oracle_t21_cov_539.py --mutate).
# Inputs: T21_OEM_KO, T21_RECOVERED_O, T21_RECOVERED_NOINL_O, python3 unicorn + pyelftools; else SKIP.
N=check_t21_probes_539; SET=probes; SPECS="t21probe_core t21probe_fs t21probe_vic"
. "$(dirname "$0")/t21_cov_539.inc.sh"
