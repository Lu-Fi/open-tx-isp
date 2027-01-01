# Unicorn oracles (T40)

Host checks that compare our C code with the instructions of the vendor module under the Unicorn
emulator:
`t40_ccm_conv_host t40_ccm_chain_host t40_ct_chain_host t40_dmsc_chain_host t40_mdns_chain_host t40_ysp_chain_host t40_ydns_host t40_gib_host t40_lsc_host t40_blc_host t40_ae_leaf_host t40_clm_host t40_ae_target_host`
`t40_ccm_conv_host t40_ccm_chain_host t40_ct_chain_host t40_dmsc_chain_host t40_mdns_chain_host t40_ysp_chain_host t40_ydns_host t40_gib_host t40_lsc_host t40_blc_host t40_vawb_oracle t40_ae_leaf_host t40_clm_host`
`t40_expo_fs_host` (#505: VIC frame-start accounting, AE sensor slot arming, fs/fd worker slot walk; `T40_OEM_KO`)
(need `T40_OEM_KO`, and `T40_CC` for the chain ones), and
`t40_bcsh_dn_host` (`T40_TUNING_BIN`, or the initialised `external/ingenic-sdk` submodule).

In a plain `make -C tests check` they print `SKIP` and exit 0 when the inputs are missing (the default flow
stays usable without vendor files). Such a SKIP counts as passed, so `check` ends with a line
`!!!! N oracles SKIPPED (...)` naming them. Do not read a green `check` as "oracles ran" when that line is there.

GitHub (`.github/workflows/tests.yml`) runs `check-par` without vendor files. A new test that needs them goes into
`ci_needs_vendor.txt` (with ` red` behind the name when it fails instead of skipping), else the run is red. `ci_result.sh` prints the failed, skipped and listed tests.

On the Lu-Fi build host `tests/oracle_local_defaults.sh` supplies default inputs (T23/T40 vendor ko and Kbuild
command files under `ORACLE_LOCAL_DIR`) for the scripts that source it (#1564: `t23_lift_1539_check`,
`t40_lockpath_1564_check`); unset variables stay unset elsewhere.

`make -C tests check-oracles` runs only the oracles with `T40_ORACLE_STRICT=1`: a SKIP is a failure.
Required before a merge that touches the T40 colour/denoise/GIB/LSC chains.

Inputs (vendor files are never part of the repository):

    export T40_OEM_KO=<tx-isp-t40.ko of a vendor firmware of the same ISP generation>
    export T40_CC=<mipsel-linux-gcc of any thingino toolchain>
    export T40_KBUILD_CMD=<driver/t40/.tx_isp_t40_recovered.o.cmd of a thingino T40 build>   # check-oracles builds T40_RECOVERED_O and T40_RECOVERED_NOINL_O of this tree from it (t40_recovered_o.sh)
    export T40_OEM_KO_FAC=<tx-isp-t40.ko of the factory Eufy firmware>   # t40_ae_leaf_host only (3 functions, see below); .data must be 190016 bytes (md5 5cc09743), the script refuses others (#1642)
    export T40_TUNING_BIN=<a T40 sensor tuning bin, e.g. external/ingenic-sdk/sensor-iq/t40/gc2053.bin>
    python3 -m pip install unicorn pyelftools   # if missing
    make -C tests check-oracles

## Which vendor module (2026-11-03, #85)

Two Eufy T8416 vendor builds of `tx-isp-t40.ko` exist (both `20220601a`, both with symbols):
- the thingino vendor image build (`ingenic-sdk` prebuilt, `.data` 189632 bytes): what the camera runs as the vendor
  stack in every vendor-vs-open comparison. This is the reference (`T40_OEM_KO`) for all oracles.
- the factory Eufy firmware module (`.data` 190016 bytes): the one the old mechanical translation of the CT/EV colour chain
  came from (removed 2026-11-03, #85: the chain is the checked C of `tx_isp_t40_ct_chain.h`).

Function-level diff (instructions with relocations compared by symbol, `jr`/`jr.hb` and trailing `nop` ignored):
974 functions identical, 186 differ, 26 only in the factory build, 29 only in the vendor image build.
- Identical in both: every function of the CT/EV colour chains and their init (`tisp_ct_update`, `tisp_ccm_main_ct_update`,
  `tisp_ccm_main_ev_update`, `tisp_ccm_ev_ct_update`, `tisp_lsc_ct_update`, `tisp_lsc_real_write_lut`, `tisp_bcsh_main_ct_update`,
  `tisp_bcsh_main_ev_update`, `tisp_ccm_main_init`, `tisp_bcsh_main_init`, `tisp_lsc_init`, `tisp_clm_ct_update`) and the 26 `.data`
  objects that init reads (CSC tables, `stMainBcshInterOri`, `stMainCcmInterOri`).
- Different, used by an oracle: `tisp_awb_main_process`, `tisp_awb_params_refresh`, `tisp_awb_main_ev_update` (factory: wide/tele
  dual-sensor AWB; `tisp_awb_calc_tele_gain`, `tisp_awb_set_wide_tele`, `awb_wide_tele_para*` exist only there), `tisp_mdns_func_en`,
  `tisp_g_draw_attr`, `isp_vic_interrupt_service_routine`. All oracles pass with the vendor image build; see the #85 comment of
  2026-11-03 for the run with the factory module.
- Different elsewhere: AE (25 functions, flicker detect / AE step API only in one build each), CLM parameter get/set and `ct_interp`,
  GIB/BLC print helpers, MSCA, VIC/ISP core glue.

## T32 host oracles (tests/t32_oracle, planned work)

**In next the reference C is not present** (`t32_oracle/ref/` stays on `claude/t32-ds-batch` until upstream PR #15 lands):
every `t32_*_oracle` then prints `SKIP (reference C not in next ...)` and exits 0 (a failure under `T40_ORACLE_STRICT=1` /
`check-oracles`); `t32_tmotab_check` and `t32_rdnstab_check` skip the same way when commit 2e2e06bc is not in the repository.
Run the T32 oracles on `claude/t32-ds-batch`.
`t32_mutstale_check` (in `make check`, openimp #1804) needs no reference C: it fails when a sed mutation line of a
`t32_oracle/*.conf` or `t33_binoracle/*.conf` no longer changes its header in `driver/t32`, so a rename or rewrite of the driver
text must move the mutation lines with it (in reference mode `run.sh` would report them as "mutation did not apply").
`t32_mutbuild_1910_check` (in `make check`, openimp #1910) and `t32_mutbuild_check` (every conf, about 10 000 compiles, a target
of its own) close the other half, also without the reference C: a mutation that applies but no longer compiles (its replacement
names a variable the driver renamed) is a `NOBUILD` line; `-fsyntax-only`, so a warning that needs the optimiser is still left
to `run.sh` ("mutation does not build").
Reference fixes for the stock of the camera: `fix_csc_api_get.sh` (bcsh, bcshf: tx-isp-t32.ko 71bfc866 `tisp_csc_api_get`
always copies the CSC API image, openimp #1805).

Reference = Matt Davis' mechanical MIPS-to-C recovery of the vendor T32 module (opensensor/open-tx-isp PR #15, branch
`t32/recovered-baseline` 2e2e06bc), the needed functions copied unchanged into `t32_oracle/ref/` by `t32_oracle/import_ref.sh`
(provenance header). They build for the host with `ref_compat.h` + `env.c` (non-PIE, all memory below 4 GiB, o32-shaped stubs; memcpy
and __ashrdi3 renamed by objcopy). `t32_oracle/run.sh <name>` builds `<name>.c` with `<name>.conf` (REFS, HDR, MUTATIONS), compares
every register write and memory output with our `driver/t32` header, then requires every listed one-token mutation of HDR to be detected.
The mutants are independent and run in parallel (`T32O_JOBS`, default all CPUs); one that needs more than twice the time of the unmutated
oracle plus 20 s is cut off and counts as detected (it no longer ends, the original does). Each oracle runs once in `make check`.
A REFFIX copy (build-time fix or truncation, e.g. trunc_t41.sh with `T32O_STOP`) is content-addressed under `out/refp/<cksum>/` and
reference objects are built with `CCACHE_DISABLE=1`: the truncation variants of one reference have the same size and once shared one
path, so a concurrent run or ccache handed out the object of another variant (openimp #278). Mutants live in `out/mut/<oracle>/`, so
different oracles may run at the same time in one worktree.

- `t32_tmotab_check` (openimp #280): the vendor tables of `driver/t32/tx_isp_t32_tmotab.h` (tisp_tmo_adr_fpga & co) are compiled, dumped and compared with `data.c` @ 2e2e06bc (offsets from `data-aliases.lds`); `t32_tmo14*_oracle` add 1000 cases (`T32O_NREAL`) with these real tables on both sides.
- `t32_bcshf_oracle`: BCSH per-frame (ev/ct update, raw-exposure mode, frame-done write, calc modes) vs the vendor functions; uses REFFIX (a build-time fix of one reference copy, see fix_bcsh_adjust_hue.sh); same IQ-bin rule as above.
- `t32_gammaf_oracle`: gamma per-frame (ev_update, frame done, single + multi-curve, API curve) vs the vendor functions; same IQ-bin rule as above.
- `t32_ccmf_oracle`: CCM per-frame (ct_update / ev_update, cache, API override) vs the vendor functions; same IQ-bin rule as above.
- `t32_ccm_oracle`: `t32_ccm_init` vs `tisp_ccm_init` chain. Random inputs always run; the IQ-bin part needs
  `T32_IQ_DIR=<dir of T32 *.bin>` (e.g. `ingenic-sdk/sensor-iq/t32` of a thingino build dir), else it prints `SKIP (` (counted as skipped).

## t40_bcsh_dn_host

- `t40_vct_host` (host run of the mechanically translated CT/EV chain) was removed on 2026-11-03 together with that translation
  (#85); `t40_ct_chain_host` checks the C chain against the OEM instructions.
- `t40_bcsh_dn_host` is not a mismatch: the strict run failed because the `external/ingenic-sdk` submodule is not initialised, so the
  default tuning bin is missing. With any T40 tuning bin it passes (0 words differ), e.g. the Ingenic T40 SDK `resource/sensor_settings_t40/gc2053-t40.bin`
  (also sc200ai, os08a10, gc4653: all PASS): `T40_TUNING_BIN=<bin> make -C tests t40_bcsh_dn_host`.

## AWB chain (2026-11-06, #84)

`t40_vawb_oracle` runs `tools/ko_emu/diff_awb_chain.py`: the C of `driver/t40/tx_isp_t40_awb_init.inc`, `_main.inc` and `_gain.inc`
(built for mipsel by `tests/t40_vawb/build_emu.sh`) against the vendor module, 12 functions (params_transmit/refresh,
set_hardware_param, dn_params_refresh, main_ev_update, ev_update_Ywgt, long_par_update, spec_calculate, set_regional_threshold,
set_lum_th_freq, tgain_update, set_gain), 100 random states each, every byte of both channels' state plus the register log, and 7
one-token mutations of the newer-build code (luma thresholds by exposure value, main_ev_update tail call) that must be detected.
Checked with the vendor module of the #84 light-box runs (md5 e48557c2) and the Eufy firmware module (H20240605a, e64d88e9): 0 mismatches.
`tests/t40_vawb_host.sh GR_REF=...` compares against the translation of an earlier OEM build; it clears a mode word of 1 (that build
has no exposure-value branch) and adds the main_ev_update tail call to its reference.

## BLC (2026-11-03)

`t40_blc_host` covers `driver/t40/tx_isp_t40_blc.h`: `ag_interp`, `calc_digital_gain`, `write_reg`, `ag_long/short_frame_update`,
`ae_write_dgain`, `init`, `dn_params_refresh` and the gain-parameter entry the `enable_blc_lit` path uses (1000 calls per function, both
channels, black-level values at 0/0x7ff/0x800/0xfff/0x1000/0xffff, gains on the 1024 hysteresis step and on the 16.16 index limits, digital-gain
terms on the shift-ladder boundaries, Bayer types 0-3 and out-of-range, 48 source mutations that must be detected). The OEM divides by
zero for a maximum black level of exactly 4096 (undefined result): those calls are counted as skipped, the C returns 8192 there.
BLC is gated by the bypass flag of the sensor bin (the Eufy sc830ai bypasses it): the oracle proves the code, the effect on a picture needs a
sensor with BLC switched on.

## AE leaf and parameter functions (2026-11-03, #85 class A/B)

`t40_ae_leaf_host` covers `driver/t40/tx_isp_t40_ae_leaf.h`: `tisp_ae_g_luma`, `g_comp`, `get_state`, `sensor_trig`, `ev_start_set`,
`algo_deinit_internal`, `get_hist_bin`, `set_hist_bin`, `get_y_zone`, `g_scene_luma`, `s_comp`, `api_set_exp_list`, `tisp_s_ae_explist`,
`tisp_s_ae_exprinfo_attr`, `tisp_s_ae_scence_attr`, `tisp_g_ae_scence_attr` (1000 calls per function on a random universe: both 0x164-byte AE contexts
with their pointer fields aimed at random buffers, the stM/SAeOuter blocks, ae_cache, tparamsN, tisp_tattr, hist-last arrays; every byte of the test heap
and of the globals, the return value and the calls to the not-converted callees and the AE locks are compared; 60 source mutations that must be detected).
`tisp_ae_sensor_trig`, `ev_start_set` and (through it) `s_scence_attr` differ between the two Eufy builds: the vendor image moved the ae_cache fields (trigger flag
at +1296 instead of +1292) and stores `ae_cache[ch] + 1297` in ev_start_set. The driver uses the factory layout, so those three are compared with the factory module
(`T40_OEM_KO_FAC`); without it they are not compared (a note, a failure with `T40_ORACLE_STRICT=1`). Skipped calls: an empty zone geometry (OEM `divu` by zero).

Class C (2026-11-04, #204 part 2): `tisp_ae_roi_point` and `tisp_ae_sepc_area` (vendor image `0x3175c` / `0x39c98`) are in the same header and oracle; `system_reg_write` and
`isp_printf` are logged on both sides (register, value, message text, arguments), 19 more mutations. The vendor image is the reference. The factory build differs: its
`tisp_ae_roi_point` has no early return on a bad or too large window (it prints and then writes the registers anyway; `roi_point_fac` compares only the valid-window
path with it) and its `tisp_ae_sepc_area` is another body (other clamp/store order, extra `printk`), so that one is not compared with it. Skipped calls: a zero frame size
(OEM division by zero in `fix_point_div_32`).

Setters (2026-11-06, #204): `tisp_ae_main_min_max_set` / `tisp_ae_sec_min_max_set` (vendor image `0x29d64` / `0x2af18`, `min_max`) and `tisp_ae_set_exprinfo_attr`
(`0x2bde4`, `set_exprinfo`) moved from `tx_isp_t40_recovered.c` into the header. Reachable from user space: min/max through `/dev/tisp` ioctl `0x20007406`
(`tisp_set_ae_minmax`, word 3 != 0 = sec), exprinfo through `IMP_ISP_Tuning_SetAeExprInfo` with vinum 1 (vinum 0 is served by the driver's own frame-AE hook).
The OEM min/max takes the 164-byte block by value (a0..a3 + stack), the C a pointer to the same heap block. `tisp_s_ae_exprinfo_attr` now runs the real
`set_exprinfo_attr` on both sides (no hook). `isp_printf` is logged with all `%d` arguments; the OEM prints A[26] (not A[27]) in "short it_manual", the C does the same.
The two Eufy builds have the same instructions for these three (only the `.bss` offset of `pst{Main,Sec}AeOri` and the string labels differ), so they are also
compared with the factory module (`min_max_fac`, `set_exprinfo_fac`). Skipped calls: times in us (A[0] != 0) with a zero line time (OEM `divu` by zero).
22 more mutations (113 in total; the roi_point `x1 <= x0` mutation now runs 400 calls, the new buffers changed the random stream).

## AE target and metering (2026-11-06, #84)

`t40_ae_target_host` covers `driver/t40/tx_isp_t40_ae_target.h` (`tools/ko_emu/diff_ae_target.py`, vendor image module): `tisp_ae_long_target`
(return value, random sorted / unsorted node lists, Q 0/4/10/16), `tisp_ae_long_weight_mean2` (metered luma; Pweight off, AE-cache override off, random
zone geometry, weights, band sums / counts, p3/p4/p10), `tisp_ae_long_alogrithm` (band parameters handed to weight_mean2 for highlight modes 0..3 and
scenes 0..2 / other, luma handed to `tisp_ae_long_tune2`; weight_mean2 hooked), `tisp_ae_long_tune2` up to its two `tisp_ae_long_target` calls (both
EVs and the scaled EV / target lists; the target hooked) and `tisp_ae_s_comp` (the stored target-scale word). 21 source mutations. Without vendor files
only the host inverse-gamma part runs.
## Gamma EV follow-up (2026-11-06, #204 part 3)

`t40_gamma_ev_host` covers `driver/t40/tx_isp_t40_gamma_ev.h` (`tools/ko_emu/diff_gamma_ev.py`): `tisp_gamma_interp_by_ev` (skip / force, ties,
EV at node +-1, unsorted tables, the sc830ai / gc2053 day table in 30 % of the cases), `tisp_gamma_strength_transform` (129-entry LUT) and the
`tisp_gamma_ev_update` gate (EV hi word saturation, manual 0/1/2, cadence against `gamma_wlut_frequency` with 64-bit frame numbers; the armed
write is seen through a hook on `tisp_gamma_prepare_write_lut`), 1000 calls per kind against the vendor image build (also passes with the
factory module). 14 source mutations. Not covered: the driver glue (`t40_gamma_ev_update`, the soft writer, the TOP bit 10 call site, the
WDR store); see the deviations in the header.

## T23 AWB luminance threshold (2026-11-07, #231)

`t23_awb_lum_oracle` runs `driver/t23/audit/awb_lum_emu.py` (pure-Python MIPS emulator, no Unicorn): the built
`driver/t23/tx-isp-t23.o` (`t23x_awb_set_lum_th_freq` + `t23_aelift_mean_update`) against the vendor
`tiziano_awb_set_lum_th_freq` / `tisp_ae_mean_update`, 0xb038 and wmean_new frame by frame. Needs
`T23_OEM_KO=<vendor tx-isp-t23.ko (ISVP T23 1.3.0), md5 8237acb1..., the ko of the T23 lift>` (the frozen lists of
t23_blob_rel_1413 / t23_deep_oracle_1491 come from it; the T23DL stock ko 5da49680 has a shifted .data, #1646) and a built T23 module (`T23_OBJ`, default
`driver/t23/tx-isp-t23.o`; the .ko has no local symbols); else SKIP.


## T30 -O0 vs -Os gate (2026-11-13, #274 / #478)

`make -C tests t30_optdiff` (`tests/t30_optdiff.sh`, not in `check`: about 15 min at `JOBS=4`) compares two builds of the
same T30 source, `TX_ISP_T30_OS=n` (-O0) and the default `TX_ISP_T30_OS=y` (-Os). Run it before every T30 release / change of the -Os flags.

    SOC=t30 TX_ISP_T30_OS=n ./build_local.sh && ld -r -o /tmp/o0.o driver/t30/tx_isp_t30_{recovered,math,exposure}.o
    SOC=t30 TX_ISP_T30_OS=y ./build_local.sh && ld -r -o /tmp/os.o driver/t30/tx_isp_t30_{recovered,math,exposure}.o
    T30_O0_O=/tmp/o0.o T30_OS_O=/tmp/os.o JOBS=4 make -C tests t30_optdiff     # ld = mipsel-linux-ld of the toolchain

1. `tools/ko_emu/seq_yuv.py`: matrix_yuv_initialize, then saturation 128 / 0 / 230 / 128 through matrix_yuv_update; the 0x540..0x7b0
   writes must be identical in both builds with the stack pre-filled 0x00 and 0xa5.
2. `tools/ko_emu/optdiff.py`: every function of both objects in Unicorn on the same random arguments, heap, low memory and
   .bss (SHARDS shards, a shard restarts after a Unicorn crash). UNINIT = depends on the stack fill, OPT = differs between the
   builds. Every function with such a hit must be listed in `tests/t30_optdiff_baseline.txt` (reviewed fuzz artefacts: fuzzed
   `_Bool`/`u8` arguments, `kmalloc` constant folding, step limits); a new one fails. Single thread, no IRQ interleaving.

The vendor comparison of the same YUV sequence is the `matrix_yuv` case of `t30_lift_oracle` (in `check`).

## BCSH hue oracles (`xsoc_hue_oracle.sh`, openimp #1630)

`make -C tests xsoc_hue_<t10|t20|t30|t32|t33|t40|t41>` runs the hue stage of the BCSH matrix against the vendor module in Unicorn
(`tools/ko_emu/oracle_xsoc_hue.py`) with random hue and matrices; the oracle must not use the neutral hue only (#1621 class).
Inputs: `T10_OEM_KO` / `T20FW_VENDOR_KO` / `T30_OEM_KO` / `T32_OEM_KO` / `T33_OEM_KO` / `T40_OEM_KO` / `T41_OEM_KO`, `T40_CC`
(or `T33_CC`), unicorn + pyelftools; t10/t20 also need the `external/ingenic-sdk` submodule, t30 a built `driver/t30/tx_isp_t30_recovered.o`.
`xsoc_hue_t32_mut` / `_t40_mut` / `_t41_mut` build a deliberately wrong wrapper that must be reported.

## T30 vendor-module checks in `make check` (inputs)

All of them print `SKIP` and exit 0 when an input is missing (a failure under `T40_ORACLE_STRICT=1`).

- `t30_lift_oracle` (`t30_lift_oracle.sh`, `tools/ko_emu/diff_t30_lift.py`): our `driver/t30/tx_isp_t30_recovered.o` against the vendor
  module, both in Unicorn. Inputs: `T30_OEM_KO=<vendor tx-isp-t30.ko 4ea12e1f>`, a T30 build (`SOC=t30 ./build_local.sh`; the
  object defaults to `driver/t30/tx_isp_t30_recovered.o`, override with `T30_OPEN_O`), `python3 -m pip install unicorn pyelftools`.
  `N` (default 200) is the number of random inputs per case.
- `t30_core_slake_oracle`: needs `T30_OEM_KO` and a built open module (`T30_OPEN_KO`, default `driver/t30/tx-isp-t30.ko`).
- `check_t30_temper.sh`: compares against the SDK system table in `T30_SDK_DIR` (default `external/ingenic-sdk/3.10.14/isp/t30`,
  needs the submodule), else that part is skipped.

## T31 defog bank (`t31_defog_bank_host`)

The static checks always run; the Unicorn part needs `T31_OEM_KO=<vendor tx-isp-t31.ko>` and `T31_TUNING_BINS=<directory with T31
sensor tuning bins>`, else it prints `SKIP`.

## T33 binary oracle (`tests/t33_binoracle`, openimp #99)

`t33_binoracle/run.sh <block>` (make target `t33_binoracle_leaf`, part of `check-oracles`) runs single functions
of the vendor `tx-isp-t33.ko` in Unicorn next to our C of `driver/t32/tx_isp_t33_*.h`, built for mipsel with the
vendor calling convention (`<block>.c`): `tools/ko_emu/t33_binoracle.py` compares the return value, every pointer
argument's buffer and the listed globals on random and edge inputs (spec in `<block>.conf`, FUNCS), then each
MUTATIONS line (`header|from|to`) must be detected. Inputs: `T33_OEM_KO` (vendor module, local only), `T33_CC`
(else `T40_CC`); SKIP without them. A new block = `<block>.c` + `<block>.conf` (the port loop's `--test`).
`t32-*` blocks run on the T32 module (`make t32_binoracle_<name>` sets `T33_OEM_KO` to `T32_OEM_KO`); `proof_audit.py`
rates them against `T32_OEM_KO` in the block run and in `t33_proof_audit` alike (openimp #1885).
The T33 status page counts a T33-only vendor function as proven when it is an entry point (or a callee of one)
of these blocks or of `t33_lcepf_host`.
The block `t32-mscafifo` (make target `t32_binoracle_mscafifo`, openimp #529) runs the same harness on the vendor `tx-isp-t32.ko` (`T32_OEM_KO`, local only): `tisp_msca_addr_fifo_read` vs `driver/t32/tx_isp_t32_msca_fifo.h`.
The block `t32-ldcdma` (make target `t32_binoracle_ldcdma`, openimp #751): `tisp_func_ldc_dma_cfg` / `tisp_func_ldc_dma_stride` of the vendor `tx-isp-t32.ko` (LDC memory record = `stMemInfo`) vs `driver/t32/tx_isp_t32_dma.h`.
The block `t32-topipc` (make target `t32_binoracle_topipc`, openimp #759): `tisp_top_ipc_get_mem_size` / `tisp_top_ipc_set_mem_cfg` (config words = `stMemInfo`) vs `driver/t32/tx_isp_t32_front.h`.

## T31 binary oracle (`tests/t31_binoracle`, openimp #533)

`t31_binoracle/run.sh <block>` runs the same harness (`tools/ko_emu/t33_binoracle.py`, `t33_binoracle/build_emu.sh`)
on the vendor `tx-isp-t31.ko` (H20221206a; `T31_OEM_KO`, local only; compiler `T31_CC`, else `T33_CC` / `T40_CC`;
SKIP without them) against the hand-written T31 code moved into `driver/t31/tx_isp_t31_ctev.h`. Blocks (make
targets, part of `check-oracles`): `t31_binoracle_ctev` (`tisp_ct_update`, `tisp_ev_update`: top bypass gates,
unchanged-EV skip, call order, `ev_last`; #532) and `t31_binoracle_bcshtr` (`tisp_bcsh_ev_update`,
`tisp_bcsh_ct_update`: `BCSH_real` block, `cm_ev` / `cm_ct`, `BCSH_ev` / `BCSH_ct`). Further blocks (#533):
`t31_binoracle_intp` (`tisp_simple_intp`, `tisp_dmsc_intp`; `driver/t31/tx_isp_t31_intp.h`), `t31_binoracle_ccm`
(`tiziano_ct_ccm_interpolation`, `tiziano_ct_bcsh_interpolation`; same header) and `t31_binoracle_bcshup`
(`tiziano_bcsh_update`; `driver/t31/tx_isp_t31_bcshup.h`). Vendor static locals are named with their suffix
(`cm_ev.31983`). A mutation line is split at `|`: mutation text must not contain `|`, and one VEC line holds one vector.
`t31_oracle_build_check` (plain `make check`, openimp #1573) builds every block with `BUILD_ONLY=1` against the
current `driver/t31` and checks that its mutation texts still exist, so a driver edit that rots a hand oracle fails at
once. Two T31 vendor builds are in use (86b9235f in `audit/delift/vendor-ko`, stock b5ba5fa8 in `oracle_env.sh`): name a
duplicate vendor local as `UNIQUE_SYM+OFF`, never `NAME@addr` (run.sh refuses that).

## Nightly oracle runs and T21 (openimp #539 step 5)

No oracle block lives in git for T21: `tools/ko_emu/oracle_auto.py --soc t21 --unit tx_isp_t21_recovered --all` generates one
spec per non-machine function (specgen), runs vendor `tx-isp-t21.ko` against our object in Unicorn and kills automatic
mutants; verdicts PROVEN / WEAK / DEVIATION / UNGEN per function (`<work>/<unit>.result.tsv`). T31, T21 run this way,
T10/T20 through `tools/ko_emu/oracle_specgen.py` + `tests/t10_binoracle/run_gen.sh`. The nightly table (one line per SoC: vendor ko,
compiler, test dir, generator) and the triage into cosmetic / spec gap / real difference are Lu-Fi automation (audit scripts,
not part of this repository); a function counts as vendor-proven only with a non-empty compare, >= 1 dead mutant and the
verdict PROVEN. A mutation never lands in `BUILD_BUG_ON` / `static_assert` lines or `case` labels (they only fail to build).

Since 2026-12-05 every SoC driver runs this way (T10/T20 generated + hand blocks; T21, T23, T30, T31, T32, T33, T40, T41
auto; vendor modules: SDK-built tx-isp-<soc>.ko, T32 the SDK firmware module 3de22982 (a newer vendor build; the stock of the camera is 71bfc866), T33 the stock module). Harness rules that remove address and ABI
artefacts (triage 2026-12-05):
- symtok: a return value, call argument, global word or pointer-argument word that points to the same offset of the
  same-named data object (names mapped through `specgen_alias.tsv`) or to the same string compares equal although the
  two objects place it elsewhere; two pointers into the caller's own stack frame compare equal.
  `ORACLE_NO_SYMTOK=1` restores the raw compare.
- CALLS records as many argument registers as the callee's prototype in our unit has (max 4; else 2).
- `tools/ko_emu/specgen_globals.tsv`: `ptr` (a pointer global gets a random pointee of N bytes), `size` (seed/compare a
  Optional 4th column `fn=<f,g>`: the entry applies to those functions only (#1591, user OK 2026-12-20: the T40 GIB `gib_{main,seco}_{tool,real}_para` pointers of `tisp_gib_tool_2_real` point into memory both sides map; random words made both sides fault with different fault texts and the verdict flipped WEAK/DEVIATION by seed. "Both fault = equal" was not approved).
  table past the 4096-byte cap), `set` (an ours-only guard word, spec line `SETO`), `bank VSYM:N` (the vendor array VSYM
  holds what our pointer points to, spec line `GBANK`: T31 vendor `tparams` vs our `tparams_day`).
- specgen pairs HI16/LO16 relocations in relocation-table order (two statics of one section loaded back to back were
  resolved to the wrong symbol).
Hand decisions for oracle rows (tool artefact / spec gap / cosmetic / real difference + issue) live in the Lu-Fi triage
file (`[soc:]function`); a "real difference" row always names its issue.

Generator coverage (openimp #1291, 2026-12-08); every rule compares more code, none drops a compare:
- A leaf without relocations (no `.rel.text.F`, pure arithmetic) is generated (was `NORELSEC`); a 64-bit result is RET
  `v0v1` (was `UNSUPPORTED_ARGS`).
- One-sided callees run instead of blocking the spec: a vendor module function ours does not call (ours inlined it) runs
  natively on the vendor side (`# RUN-VENDOR`), an ours-only helper of the unit (the vendor inlined it) runs on ours
  (`# RUN-OURS`); their own callees are trapped/checked the same way (depth 3, at most 24 per side) and their data
  references join the GLOBAL list. A vendor or kernel call that the other side never makes is still `VENDOR_ONLY_CALLEE`
  / `CALLEE_NOT_IN_VENDOR`.
- Name pairing: our call of X records as the vendor's `private_X` (kernel wrapper export, `CALLS private_X|X`); our
  `foo_isra_N` / `foo_part_N` is the vendor clone `foo.isra.N` / `foo.part.N`; `regtrace_X` is X when our unit does not
  define X. Vendor lock wrappers (`private_mutex_lock`, `__private_spin_lock_irqsave` ...) are NOPs, the kernel mutex
  calls of ours are silent HLE (the SILENT rule of the ours side).
- An ours-only helper that runs inside a vendor-equal caller's spec is mutated in separate helpers-only rounds (callers
  unmutated); it is PROVEN `via callers` when a mutant makes a caller differ from the vendor.
- Triage: UNGEN `NOVENDOR` (no vendor function of that name) and `NOOURS` (no symbol in our object) are classes
  `ours-only` / `not emitted`, not `spec gap`.

## Lessons (hand state specs, openimp #1173)
- A byte field inside a spec word is little-endian: pad +5 "enabled" in the word at +4 is `0x0100`, not `0x01000000`.
  The T23 ispcore_pad_event_handle spec first packed it at the wrong end (every case took the "pad disabled" exit:
  1 of 120 branches both ways).  Guard: with `--hand`, oracle_auto.py reports WEAK `low-coverage` when fewer than
  1/4 of the vendor branches run both ways.
- Never edit the driver while oracle_auto.py runs: the mutant rounds build the live tree, a mid-run edit shifts the
  inventory lines (mutants land in the wrong function).
- Kernel headers define `noinline` as a macro (`__attribute__((noinline))` around it does not compile), and gcc drops
  calls to a unit-local stub that returns a constant: use `__attribute__((__noipa__))` to keep a call the oracle
  must trap.  gcc -fipa-ra may keep a value in `$v1` across such a call: spec line `KEEPV1`.
- `make check` with `T23_OEM_KO` set for the frame-path oracle also ran t23_awb_lum_oracle against that ko (it needs
  another one) and failed.  Guard: the frame-path oracle reads its own `T23_VFP_KO` / `T23_VFP_OBJ`.
- Source guards that grep lifted text (check_t23_framedrop_wrap.sh, check_t21_t23_jalr.sh, the printf mutations) must
  be moved to the new text in the same commit as a lift.
- `t23_zrt_oracle` (#1173 stage 3) runs the fast-start lifts against the T23 Zeratul SDK ISP lib object
  `libt23-firmware.o` (ar member of the SDK's `libtxisp-t23.hex`, local only): set `T23_ZRT_O`.  The vendor object
  reads kernel globals it does not define (`frame_channel1_nrvbs` ...); a spec `GLOBAL` of such an undefined
  symbol uses its 16-byte import stub slot as the variable (t33_binoracle.py).  Our side keeps those globals
  non-static: gcc folds a never-written static to the constant 0 and the oracle then reports it "missing".
