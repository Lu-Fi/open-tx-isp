# T32 (PRJ007) open TX-ISP driver — S3 (3 channels, sensor fps)

Status: **QEMU only** (`-M ingenic-t32`, kernel 4.4.94, vendor libimp 2.2.0,
prebuilt `sensor_cv8001_t32.ko`). Not tested on a camera.

T32 is a hybrid: T41-family Tiziano ISP core, T23-style MSCA at 0xf0000,
XBurst1 CPU (MXU/MXU2, no MXU3), HERA/JPEG encoders (T23/T30 soc_vpu
family). Plan and reference traces: `audit/T32_T33_PLAN_1025.md`,
`audit/T32_S0_1025.md` in the campaign notes.

This is a new, typed driver rather than a copy of the recovered T41 module:
the T41 code is written against T41 object offsets and ioctl numbers, and
both differ on T32 (sensor registration 116 bytes, framechan ioctls nr
131-140 with a 96-byte buffer, subdevice ops at 0x108). The pieces that are
generation-shared come from the shared code instead:

| Piece | Source |
|---|---|
| sensor registry, `/proc/jz/sensor` | `driver/common/tx_isp_sinfo.c` (T32 offsets in `tx_isp_t32_sinfo.c`) |
| MSCA channel geometry rules | `driver/t23/tx_isp_t23_msca_geom.h` (T32 channel layout in `tx_isp_t32_msca.h`) |
| kernel-API wrappers for sensor modules | same set as T41 (`tx_isp_t32_funcs.c`) |

## What S1 does

- Device nodes: `/dev/tx-isp`, `/dev/isp-m0`, `/dev/misc-ivdc`,
  `/dev/framechan0-2`; `/proc/jz/isp/isp-m0` and `isp-w02` (status text).
  T33: `/proc/tisp`, the vendor tisp debug view (`echo help|0..4 > /proc/tisp`, `tx_isp_t33_tisp.c`, #589).
- `REGISTER_SENSOR`: creates the I2C client, the prebuilt sensor module
  probes, the driver copies the registration into the sensor object and calls
  its `g_chip_ident` (detection), then binds it in the sensor registry.
- Answers the libimp 2.2.0 sequence of `IMP_ISP_Open`, `IMP_ISP_AddSensor`,
  `IMP_ISP_EnableSensor`, `IMP_System_Init` and `IMP_ISP_EnableTuning`
  exactly as the vendor driver does (same ioctls, same order, same returned
  values; QEMU run s1d vs vendor r22):
  - `DRIVER_VERSION` fills a 64-byte buffer: SoC name and driver version,
    which libimp compares with its own (`driver_soc`, `driver_version`).
  - `DEFAULT_BIN` fills an 880-byte buffer with the IQ bin format version and
    SoC that libimp checks the bin against (`bin_version`), and, as the vendor
    driver, the WDR (word 852) and day/night (word 856) flags of the bin last
    set with `SET_TIZIANO_PAR` (20 bytes) for the VI in byte 862; libimp's
    `GetISPRunningMode` reads word 856. The flags survive `RELEASE_SENSOR`
    like the vendor module's (#303).
  - `ENUMINPUT` returns `{index, name[32]}`; libimp finds its sensor by name.
  - `MEMORY_MALLOC`/`FREE`: page-contiguous buffers returned as `{kva, pa}`;
    libimp maps them through `/dev/mem` and loads the IQ bins into them.
  - `S_INPUT` returns the sensor size as `w << 16 | h`.
  - `GET_ISP_MEM_INFO` returns the ISP working-memory size
    (`tx_isp_t32_mem.h`, same value as the vendor: 0x9f9000 at 3840x2160,
    `isp_memopt` 1500); IPC (RISC-V) memory 0.
  - `SET_ISP_MEM_INFO` programs the MDNS planes in that memory
    (`tisp_mdns_set_mem_cfg`: 0xd040 / 0xd080 / 0xd050..0xd05c, openimp #850).
- Start-up on the T32 silicon (openimp #850, device-proven on PRJ007 gc4653):
  `S_INPUT` runs `tisp_top_ipc_init` (0x1080..0x10c8, T32 layout with 0x1090 = 1;
  the T33 layout is separate) after the core reset and sets the defog statistics
  DMA area (0xa210..0xa21c); without the IPC words the IPC start 0x1040 = 1 stays
  pending and no frame reaches the core. Before 0x1040 = 1 a guard bypasses MDNS /
  defog when their DMA address is still 0 (the running core would write to
  physical 0 and hang the SoC); this guard is beyond the vendor (user OK
  2026-11-24, docs/BEYOND_VENDOR.md). QEMU does not model the IPC gate.
- Register-list completion on the T32 silicon (openimp #852, device-proven on
  PRJ007): a list starts with 0x2c = 2; its bit in 0x22014 / 0x22010 stays set
  after the list ran until the interrupt handler writes the list-done status
  (st[5], 0x300d8) to 0x2202c (write-1-to-clear), as the vendor
  `lib_tisp_intp_handler` does (0xac390). Writing 0 there (before #852) left
  0x22014 = 0x20000 and the stream-on poll timed out. QEMU clears the bit by
  itself.
- Day/night bin switch (`SET_TIZIANO_PAR` while streaming): `lib_tisp_set_csccr` writes the CSCCR UV
  clip like the vendor (0xb043c): night 0x14054 = 0 (grey picture), day 0x14054 = 0x007fff80, both with
  0x14010 = 0xffffffff (openimp #853). The vendor writes the day values one / two frames later from
  `tisp_top_frame_count` (0xafbc4); the T32 frame count is not wired, so they are written at once inside
  the VIC hold of the switch.
- Day/night bin switch, block refreshes (openimp #534): `lib_tisp_refresh_para` (vendor 0xc0714) runs
  the blocks' dn refreshes in the vendor order on the live T32 states: top (0x40 / 0x60 / 0x6c), dpc,
  gib, AE (zone registers, deflicker, `ae_cache + 0x505`), AWB (`t32_awb_dn_params_refresh`), TMO, dmsc,
  gamma, CCM, CLM, BCSH (ct fan-out states), ysp, mdns, ydns, sdns, cdns, defog, LCE, rdns, CSCCR. The
  vendor rewrites tparamsP in place (`tisp_bin_data_parse`); the driver copies the new bin's section (and
  its knot payload) over the block's own copy. Not refreshed: LSC (PRJ007 day / night LSC data are
  identical), DECMP (the T32 stream-on does not program it), TMO in ADR mode (vendor tables not carried).
  `/proc/jz/isp/isp-m0` lines `t32 binsw` / `t32 binsw dn` count them. CSCCR modes above 2 use the
  section's own ranges at stream-on too (vendor .rodata 0x2620 = 01 01 01 00).
- Defog (`tx_isp_t32_defogd.c`, openimp #854, `t32_ported_paths` bit 20): the
  vendor flow on the oracle-proven ports. Stream-on runs `tisp_defog_init` on a
  copy of IQ section 14 (656 bytes, tuning base + 0x8204) with the sensor size:
  8 KiB statistics DMA buffer (0xa210..0xa21c, 0xa20c), grid, weight curves
  (`defog_count_weight35abc`), para1 / para2, the LUT (0x320a0 / 0x320a4) and
  0xa004; bit 10 of the ISP status word 0x30028 runs
  `tisp_defog_interrupt_static` in the block dispatch (`tx_isp_t32_blkirq.c`),
  its event 3 runs `tisp_defog_par` (trans-k, `Tiziano_defog_soft`, LUT) in a
  work item once per event, the AE EV fan-out runs `tisp_defog_ev_update`, the
  bin switch `tisp_defog_dn_params_refresh`. The init writes equal the vendor
  `tisp_defog_init` write by write (`tests/t32_defogtr`, 309 writes, cv8001
  3840x2160 QEMU trace). Stream-off points the DMA registers back at the static
  area before `tisp_defog_deinit` frees the buffer. Only when the defog did not
  attach (no section, bit 20 off, no memory) is the block bypassed (top bit
  0x100), since with its reset grid it drew horizontal streaks (#852).
  - `STREAMON`/`STREAMOFF` run the sensor's own init and `s_stream`.
- Per-frame CPU like the vendor (openimp #1322): the AE / AWB statistics banks are
  read through the cache after the vendor's `private_dma_cache_sync` of the bank
  the hardware filled (`t32_hw_stat_sync`; they were read uncached, ~4 % CPU at
  25 fps), and the 16 tile groups of the LCE v4 soft path run with MXU2
  (`t32_lce_v4_mx_grp`, `tx_isp_t32_mxu2.h`) between `kernel_mxu_begin_partial(0)` /
  `kernel_mxu_end()` as the vendor's `tisp_lce_par`, after a bit-exact selftest
  per stream in the event work (`lce_mxu=0`: scalar C). Host proof: `tests/check_t32_lcemx_1322.sh`
  (lane model vs scalar, mutations), `t32_lcev4mx_oracle` (vs the vendor C).
- AWB colour temperature detection with MXU2 (openimp #1342): the candidate refinement
  (phase 5 of `tx_isp_t32_awbdet.h`, `t32_awb_ct_detect_refine_mx`) runs four zones per
  step with the vendor's lane ops (addw, sraw, subuaw, mulw, maddw, cleuw) between
  `kernel_mxu_begin_partial(0)` / `kernel_mxu_end()`, after a bit-exact selftest per stream
  in the AWB work (`awb_mxu=0`: scalar C, also at run time). It runs only with an IQ bin
  whose AWB `cand_mode` is 1 (gc4653 PRJ007 night bin; the day bin uses 0 and skips
  phases 4 to 9). Phase 1 reads the ct axes as words instead of byte by byte. T33 shares
  the code (`awb_mxu` default 1 there too since openimp #1322: the cv2005 PRJ008 bins have
  `cand_mode` 1, the scalar refinement was the largest part of its AWB frame). Host proof:
  `tests/check_t32_awbmx_1342.sh`, `t32_awbfmx_oracle`, `t32_awbctmx_oracle`.
  The weighted zone sums (phase 11, `t32_awb_ct_detect_sums_mx`, openimp #1322) are MXU2
  too, as in the vendor (mulw, maddw, srlw, sllw, andv on the four lanes); they run with
  every bin. Proof: the same guard and `tests/t33_awbct_host.sh` (whole AWB frames against
  the instructions of the vendor tx-isp-t33.ko, whose `tisp_awb_ct_detect_simd_3` is the
  T32 function instruction for instruction apart from the addresses of its statics).
- Word accessors of ported blocks are loads / stores in line, never `memcpy(&v, p, 4)`:
  the kernel build is `-ffreestanding`, so such a memcpy is a real call (the T33 AWB made
  about 7300 of them per frame, openimp #1322). The T33 LCE statistics readers load
  words, not bytes. `tests/t33_awbct_host.sh` and `tests/t33_lcepf_host.sh` hold the
  per-frame instruction counts against the vendor's.
  The 32 bit accessors of the ported blocks (`t32_ld32` / `t32_wr32` and the per-header ones) are
  one unaligned load / store in line on a little endian build, not four byte loads (a T33 AE
  frame: 178 k -> 82 k instructions, `tests/t33_aecost_host.sh`).
- Register lists (`tx_isp_t32_rcfg.h`): builder and walker for the RCFG list
  format, for S2 (the vendor driver runs one list at stream-on).

## S2: frame path (`tx_isp_t32_hw.c`, `tx_isp_t32_fs.c`)

- `S_INPUT` writes the VIC input configuration, `STREAMON` enables the ISP
  interrupt block, runs the VIC and starts the MIPI CSI host and D-PHY
  (values and order of the vendor trace; derived from the sensor attributes
  since S3).
- `/dev/framechanN`: `REQBUFS`, `QBUF`/`DQBUF` (96-byte buffer, geometry from
  QBUF word 19 and stride word 17), `STREAMON`/`STREAMOFF`, `LISTEN_BUF`
  (`listen_timeout_ms`). Queued buffers go to the MSCA channel's push FIFOs;
  the ISP interrupt (INTC 29, `isp_irq`) drains the done FIFO (UV read
  before the Y pop) and wakes the listener. The done buffer's time stamp
  (DQBUF words 5/6) is the raw monotonic clock, as the vendor's
  `frame_chan_event` (openimp #884; vendor libimp compares it with
  `CLOCK_MONOTONIC_RAW`). VIC interrupt: INTC 30
  (`vic_irq`). Closing the channel stops it.
- QEMU (vendor libimp 2.2.0, `sensor_cv8001_t32.ko`): FrameSource 10/10
  frames at 1920x1080 and 5/5 at 1280x720 with the model's colour bars, JPEG
  and H.264 encoders bound to channel 0 deliver 10/10, full teardown
  (`DisableSensor`/`DelSensor`) returns 0, rmmod/modprobe cycles with frames
  are clean.

## S3: sensor attributes, frame rate, channels 1/2, register lists

- VIC and CSI/D-PHY values derived from the sensor attributes
  (`tx_isp_t32_vic.h`; formulas in the header): line words, `csi_fmt`,
  `mipi_sc` control word, crops, frame mode; lanes and the D-PHY settle value
  from the lane clock. Identical to the vendor's writes for the cv8001 (67/67).
  DVP sensors and CSI host 1: refused (not referenced yet).
- Sensor frame rate: isp-m0 tuning id `0x08000070` (`num << 16 | den`); GET
  answers the sensor's rate, SET calls the sensor's
  `TX_ISP_EVENT_SENSOR_FPS` (frame length over I2C), as tisp does.
- `/dev/framechan0-2`: each channel gets size, crop, scaler steps (input /
  output in Q14) and its parameter words at `STREAMON`; no upscaling.
- Register lists (`tx_isp_t32_rcfg.h`): both command kinds (consecutive
  registers, bit 31 set; one table port, bit 31 clear). The stream-on list
  (table word 49, `0x22014` bit 17) runs at `STREAMON`; it is empty until
  tisp fills it (S4).
- QEMU (vendor libimp 2.2.0, our QEMU build with the cv8001 frame timing from
  its HTS/VTS registers): ch0 1080p + ch1 640x360 + ch2 720p at 14.7 fps
  (sensor 15/1), `SetSensorFPS(10/1)` -> 9.9 fps, 5 reload cycles clean.

## S4 (in progress): MSCA polyphase curves, stream-on list, statistics, front end

- At every channel start the driver loads the polyphase filter curves of all
  three channels through the MSCA shadow port (`tx_isp_t32_msca_curve.h`,
  flow of the vendor `tisp_msca_curve_calc` / `tisp_msca_ch_curve_write`):
  ratio out/in in Q14 (limit 27306), 25 samples of a Lanczos-2 shaped kernel,
  8 phases x 6 taps normalised to 2048, 13 words per direction at
  `0xf0820 + ch * 0xa0` (vertical +0x50), the tail field 0x5a at `0xf09e0`,
  the pair count to `0xf8100`. Unused channels get the flat 6-tap box.
  The kernel table is the vendor's (data transcribed from the vendor
  module's .rodata; `tools/t32_msca_sinc_tab.py` computes its shape, which
  missed 6 of 75 traced coefficients by 1 of 2048). The vendor leaves a not yet used channel 2 out of the first
  blocks; the driver always loads all three.
- `+0x28` filter-select pulse per channel (cv8001/PRJ007 values 0x41, 0x01,
  0x00 until the IQ bin parser provides them), as the vendor.
- QEMU (run s4a, vendor libimp 2.2.0): 3 channels 1080p/640x360/720p 8/8
  frames each, 14.7 fps; MSCA writes = vendor run v1 except the curve LSBs.
- Stream-on register list = the LSC block from the IQ bin
  (`tx_isp_t32_lsc.h`, flow of the vendor `tisp_lsc_init`,
  `tisp_lsc_calc_para_refresh`, `tisp_lsc_interp_by_tgain`,
  `tisp_lsc_write_all_reg`): parameters at bin + 0x98 + 0x68c4 (block id
  0x0134da11, also written to 0x5000), grid from the sensor size and the
  cell size, the 13 control registers 0x5040..0x5070, the mesh (1152 cells,
  3 words each) through the port 0x32020/0x32024, 0x2f4 = 0. Built from the
  cv8001 PRJ007 bin at 3850 K it is identical to the vendor's list (3479 of
  3479 words, host test with the bin and the r20 dump). Stage 1: between two
  colour temperature tables the nearer one is used (the vendor blends them;
  `tisp_lsc_interp_by_ct` is stage 2), the colour temperature is the module
  parameter `lsc_ct` (vendor init 5000, no AWB yet), gain 0. The QEMU model
  does not execute T32 lists: QEMU shows the list built and run (run s4c,
  3 channels 8/8 frames), the picture effect needs a camera.

- AE and AWB statistics engines initialised from the IQ bin at stream-on
  (`tx_isp_t32_stats.h`, flow of the vendor `tisp_ae_malloc_cfg`,
  `tisp_ae_set_hardware_param`, `tisp_ae_roi_point`, `tisp_awb_malloc_cfg`,
  `tisp_awb_set_hardware_param`, `tisp_awb_set_regional_threshold`,
  `tisp_awb_set_lum_th_freq`): zone grid, ROI, thresholds (EV 1024 as
  `tisp_awb_init`), buffers (AE 4 x 4 KiB zones + 4 x 2 KiB histograms, AWB
  4 x 0x7000). Against the vendor's AddSensor writes (cv8001 bin, 3840x2160):
  50 of 50 identical apart from the buffer addresses (host test with the bin;
  QEMU run s4g). The blocks are IQ bin sections 1 (AE, bin + 0x104) and 2
  (AWB, bin + 0xddc) of the section table the vendor's `tisp_bin_data_parse`
  walks (`tx_isp_t32_iq.h`: 28 x { enable, length } at 0x14, sections packed
  from 0xa0); the vendor copies each to its own tparamsP offset (AE + 0x68,
  AWB + 0xd40, LSC + 0x68c4), which explains the former 4-byte AE question.
  Stream-on checks that the bin's table puts them there.
  The engines are switched off before their buffers are freed (#132 lesson).
  Statistics interrupts (0x30028 bits 3/4/5) are counted (proc).

- **Bring-up controller, not the vendor AE/AWB** (`bringup_ae=1`, default off):
  scaffolding only, until the vendor AE flow is reimplemented. Every AE
  histogram interrupt schedules a work item that reads the histogram buffer
  written last (0x1708c bits 1:0; 256 bins of 24 bits, two per 64-bit word),
  takes the mean bin and scales the integration time by `bringup_target` /
  mean (at most x4 / x0.25 per step, 1 .. VTS - 4 lines, gain unchanged)
  through the sensor's EXPO event (0x02000017). No AWB, no tuning. QEMU run
  s4h: 13 histogram interrupts, 5 steps, the sensor ioctl accepted each; proc
  shows steps, last mean and integration time.
- **Vendor AE chain, in progress (openimp #234)**: the AE context init
  (`tx_isp_t32_aeinit.h`, `t32_ae_ctx_init` = state part of `tisp_ae_init`,
  oracle `t32_aeinit_oracle`) and the fixed point maths
  (`tx_isp_t32_aemath.h`, oracle `t32_aemath_oracle`) are ported and proven on
  the host. The driver builds the context at stream-on (`t32_pf_attach_ae`,
  `t32_ported_paths` bit 10, sensor block via `lib_tisp_sync_sensor_attr`)
  and writes the init tail registers. Since 2026-11-11 (part 3) the vendor AE
  runs per frame (`tx_isp_t32_ae.c` on `tx_isp_t32_aechain.h`, oracle
  `t32_aechain_oracle`, all 67 bins, 23k frames bit-exact against the whole
  vendor chain): every AE zone interrupt runs `tisp_ae_interrupt_static` (+
  `tisp_ae_long_ev_alloc` once the tune ran) and `tisp_ae_calc_process`
  (par_update_trig, algorithm = weight_mean + flicker + tune, long_process);
  sensor exposure as packed it | again << 16 (TX_ISP_EVENT_SENSOR_EXPO), queued and
  sent at the next VIC 0 frame start by an `isp_fs_work` kthread like the vendor
  `fs_work_kthread` (openimp #1327); the AE frame itself runs in an `isp_ae_work`
  kthread (SCHED_FIFO 98) woken by the AE interrupt, as prompt as the vendor's
  hard-IRQ AE (the exposure word is queued by the setter, the ISP gain words are
  written before the calc), and the AE events run afterwards on the system
  workqueue, after the AWB work of the same interrupt (vendor event thread),
  event 4 (long total gain) feeds `t32_long_tgain_update` instead of
  `tisp_tgain`. The dd2d4 sensor block is `t32_ae_sensor_blk`
  (`tx_isp_t32_aesns.h`, oracle `t32_aesns_oracle`). Stats in
  /proc/jz/isp/isp-m0 ("vendor AE"). The exposure-list first-frame
  mismatch is gone (openimp #333: the vendor reads past the 2184 B state into
  the zero next-channel block; ours reads 0 there). Not QEMU / device tested
  (the #288 QEMU rootfs has no EnableTuning, so no IQ bin and no AE
  statistics; the QEMU cv8001 model has no exposure registers).
- **Vendor AWB per frame (openimp #234, `t32_ported_paths` bit 14)**: the
  state part of `tisp_awb_init` (`tx_isp_t32_awbinit.h`, oracle
  `t32_awbinit_oracle`) builds the AWB context at stream-on after the AWB
  statistics init (`tx_isp_t32_awbc.c`), and every AWB statistics interrupt
  (status bit 3) runs `tisp_awb_interrupt_static` + `tisp_awb_process`
  (`t32_awb_frame`; oracle `t32_awbchain_oracle`: init + 7990 frames through
  the whole vendor chain, bit-exact). The AE feeds the AWB as in the vendor's
  event thread: AE event 6 (long EV) -> `tisp_awb_ev_update` on an EV change,
  AE event 4 (long total gain) -> `tisp_awb_tgain_update` on a gain change,
  which re-interpolates and writes the regional / luma thresholds
  (`tx_isp_t32_awbtg.h`, oracle `t32_awbtg_oracle`). Stats "vendor AWB" in
  /proc/jz/isp/isp-m0. Host only.
- **Colour temperature fan-out (openimp #234, `t32_ported_paths` bit 15)**:
  after each AWB frame its event 11 colour temperature runs `tisp_ct_update`
  (`t32_ct_update`, oracle `t32_dispatch_oracle`, force / keep 0) on the CCM
  and BCSH states kept from stream-on (`t32_ccm_start` / `t32_bcsh_start`;
  `t32_ccm_ct_update`, `t32_bcsh_ct_update`, oracles `t32_ccmf_oracle` /
  `t32_bcshf_oracle`) and the CLM block state as `tisp_clm_init` leaves it
  (`tx_isp_t32_clmct.h`: `tisp_clm_ct_update` / `tisp_clm_ct_interp` on the
  kept state, oracle `t32_clmct_oracle`) in `tx_isp_t32_ctup.c`. LSC: see
  the next entry. Stats "ct fan-out" in /proc/jz/isp/isp-m0. Host only.
- **LSC colour temperature path (openimp #234, `t32_ported_paths` bit 19,
  with bits 11 and 15)**: `tx_isp_t32_lscct.h` ports the whole vendor
  `tisp_lsc_write_all_reg` (all modes: the completion wait for a running
  register list at 0x22014, the mesh through the LUT port: one sensor into
  the LSC register list image, else 0x32020 / 0x32024 or the shadow indices
  2767 / 2769; the registers as shadow indices or list words; the list
  trigger flag), `tisp_lsc_interp_by_ct` with its lock pattern,
  `tisp_lsc_ct_update`, `tisp_lsc_tgain_update` and
  `tisp_lsc_irq_frame_done`; oracle `t32_lscct_oracle` (d03a0 0 / 1 / 2,
  1 or 2 sensors, busy / idle, the image `tisp_lsc_init` leaves, 50/50
  mutations). `tx_isp_t32_lscct.c` keeps the LSC state and a vendor-layout
  LSC list (16 KiB, uncached) from stream-on; the ct fan-out runs
  `tisp_lsc_ct_update` on it, the long tgain update runs
  `tisp_lsc_tgain_update` on the same list (strength 0x5050 + list word 8),
  and the LSC frame done interrupt (0x300a8 bit 4 = bit 36) runs the armed
  list through table word 49 / bit 17 (`t32_hw_rcfg_lsc_trig`). Stats "LSC
  ct path" in /proc/jz/isp/isp-m0. Host + QEMU build only.
- **EV fan-out (openimp #234, `t32_ported_paths` bit 16)**: the AE event 6
  runs `tisp_long_ev_update` (`t32_long_ev_update`, oracle
  `t32_longev_oracle`): the AWB part (bit 14), `t32_ccm_ev_update` and
  `t32_bcsh_ev_update` (x = the AE brightness word) on the CCM / BCSH states
  of bit 15; defog: `tisp_defog_ev_update` (#854). Gamma, TMO and WDR EV
  updates are not wired.

- **Front end: CSC, CSCCR, ISP top** (`tx_isp_t32_front.h`, flow of the vendor
  `tisp_csc_init`, `tisp_csccr_init`, `tisp_top_init`, `tisp_top_reg_cfg`),
  written at stream-on before the statistics engines: the colour conversion
  matrix of the bin's mode (BT.601/709/2020, full/limited; the bin supplies
  the mode, the vendor loads the matrix of the mode over its working copy),
  the chroma range (mode 0..2), the ISP top size/bayer/enable registers
  (sensor size, `isp_mbus_to_bayer` for 8/10/12-bit Bayer codes, control
  bits from IQ section 0). 25 of 25 writes identical to the vendor's
  AddSensor writes (cv8001 bin, 3840x2160, SRGGB10; host test with the bin).
  The vendor writes them at AddSensor, the driver at stream-on (the bin and the
  sensor mode are known there). IQ section offsets now include the look-up
  table payloads the vendor's parse copies after sections 7, 12, 13, 19, 20
  (not counted in the table lengths): sections 8 and up were at wrong
  offsets before (none was used).

- **tisp init blocks from the IQ bin** (S4 step 5; flow of the vendor
  `tisp_*_init` at AddSensor, one header per block, written at stream-on after
  the statistics engines, `t32_tisp_init`): DMSC (`tx_isp_t32_dmsc.h`, section
  11, 175 writes), gamma (`_gamma.h`, section 13 and its curve payload, 390),
  CDNS (`_cdns.h`, section 18, 16), YDNS (`_ydns.h`, section 17, 17), SDNS
  (`_sdns.h`, section 22, 27), YSP (`_ysp.h`, section 21, 147) and CLM
  (`_clm.h`, section 20 and its colour-temperature payload, 868; the
  YCbCr -> RGB matrix of the colour space is computed from the primaries, not
  copied). The interpolated blocks run the vendor's table interpolation at the
  gain index 1.0 (as `tisp_*_refresh(0x10000)` at init); the DMSC and YSP
  register functions are a mechanical transcription of the vendor flow (the
  section is edited by them, so the driver passes a copy). Against the vendor's
  AddSensor writes (cv8001 bin, 3840x2160, SRGGB10) every block is identical
  write for write: 1640 of the 5555 writes of the vendor's AddSensor core
  phase (host test `tx_isp_t32_tisp_test` with `T32_IQ_BIN` and the local
  trace `T32_ADD_TRACE`; with the earlier front end, AE/AWB and MSCA blocks 1726).
  A block whose section is missing or has another size is skipped. Not built
  (vendor flow needs inputs the bin does not carry or vendor-internal
  tables): tmo, MDNS (its compression setting comes from the init parameters),
  RDNS (vendor smooth table), DPC, GIB, defog, CCM, BCSH, LCE, AF and the
  remaining small blocks (about 3800 writes). QEMU (debug kernel,
  `slub_debug=FZPU`, `maxcpus=1`, vendor libimp 2.2.0): the blocks' writes
  appear in the stream-on phase with the vendor's values; picture effect
  needs a camera.

- **MDNS, DPC and GIB** (S4 step 6, same scheme as above): GIB (`tx_isp_t32_gib.h`, section 8, 89 writes; written by hand from the vendor functions, RGGB-first pointer table only), MDNS (`tx_isp_t32_mdns.h`,
  section 16, 1281 writes: frame compression setup, `func_en`, the 620-write
  register refresh twice with `start`, trigger and enable) and DPC
  (`_dpc.h`, section 5, 145 writes; the long and short exposure blocks and
  the other words, the extra short-exposure words stay off with this front
  end). The MDNS compression setting is the vendor's init parameter: the ratio
  in tenths (11..20 on, 10 off), i.e. `isp_memopt` / 100; the frame
  compression setup follows from it and the frame size. All three identical
  write for write to the vendor's AddSensor writes (cv8001 bin, 3840x2160): with
  step 5 and the front end, AE/AWB and MSCA blocks 3241 of 5555 (58 %). Not built:
  tmo, RDNS and AF need vendor-internal state tables the bin does not
  carry (AF: its filter coefficient tables; BCSH/RDNS/tmo: smooth and
  default curves); defog and AF also write the physical address of a driver
  buffer.

- **CCM and LCE** (S4 step 7, same scheme): CCM (`tx_isp_t32_ccm.h`, section 12 and
  its knot payload, 24 writes: the matrix at 5000 K from the knots with the
  hysteresis, the exposure-0 table words, the 1/range factors) and LCE
  (`tx_isp_t32_lce.h`, section 15, 33 writes: block grid from the frame size,
  strength words at gain 0, the 5x5 Gaussian smoothing words, default curve).
  Identical write for write to the vendor's AddSensor writes, except LCE's five
  DMA address words, which hold the physical addresses of the two buffers the
  driver allocates for it (work 0x26400 bytes, curve 0x5a00 bytes). Refused
  (vendor compiled-in defaults): CCM sections with byte `+0x35f` = 0 or
  `+0x38` = 1, LCE at 1920x1080 or with `+0x1fb` set. 3298 of 5555 (59 %).

- **BCSH** (S4 step 8, same scheme): `tx_isp_t32_bcsh.h`, section 19 with its
  colour temperature knots, plus the colour space section (9) that the
  vendor's `tisp_csc_api_get` hands the block; 49 writes, identical to the
  vendor's AddSensor writes (cv8001 bin, 3840x2160). Flow: parameter set from the
  exposure-0 interpolation, the 5000 K matrix, saturation/contrast/brightness
  curves and the hue rotation (sine table, matrix products), register list,
  block id `0x0134dae2`. Brightness, contrast, saturation and hue start at 128
  (neutral), nothing else is copied from the vendor's compiled-in defaults.
  Refused: section byte `+0x4b1` set (other exposure keying), `+0x492` > 2,
  a colour space section with the other `+0x62`/`+0x63` path. 3347 of 5555 (60 %).

- **Clocks** (S4 step 8): the driver gets the vendor module's clocks (`div_isp`,
  `div_isps`, `div_ldc`, `gate_isp`, `div_ispa`, `div_vpu`, `gate_ivdc`,
  `gate_csi`) at load, sets the platform rates, and at the first open of
  `/dev/tx-isp` sets the parents, the working rates and enables them (the
  last release disables them). Without the `gate_isp` enable the newer QEMU
  (which gates the ISP clock) delivers no frames.

- **Per-frame ported paths** (`tx_isp_t32_tisp.c`, openimp #234): the
  oracle-proven ports of the vendor's per-frame block refreshes run in the
  driver. Every AE histogram interrupt schedules one run of the ported
  `tisp_long_tgain_update` (`t32_long_tgain_update`); its refresh hooks call
  the ported `tisp_<blk>_refresh` functions unchanged and their writes go out
  in order (direct register mode, `t32_data_d03a0` = 0). Wired: DMSC, YSP, MDNS, DPC (long-frame gain),
  CDNS, YDNS, SDNS (contexts as the vendor's `tisp_<blk>_init` leaves them:
  the init-edited section copy, zeroed value block, last gain -1, YDNS
  hysteresis -1, DMSC sharpness 0x80; DMSC and YSP: values at 0x10000 and gain 0x10000, their inits end
  with `tisp_<blk>_refresh(ch, 0x10000)`, openimp #715; YSP also keeps the section copy `ysp_paramsP`
  for `tisp_set_sharpness`, which runs on these contexts, `tx_isp_t32_sharp.h`, oracle `t32-sharp`,
  openimp #711; MDNS keeps the value block and frame size of its init), GIB, RDNS (openimp #234: context as
  `tisp_rdns_init` leaves it, vendor row table `t32_data_c0ac0` in `tx_isp_t32_rdnstab.h`; programmed at
  stream-on only on its ported path), LSC strength (`tisp_lsc_tgain_update`: register 0x5050, context
  from the stream-on list, current values as `tisp_lsc_init` leaves them, `t32_lscx_oracle`), LCE state and
  strengths (the 0x22850-byte state `tisp_lce_init` leaves, vmalloc'd, freed at stream-off;
  `tisp_lce_tgain_update` with `tisp_lce_tgain_interp_strength`, `tx_isp_t32_lcetg.h`, oracles
  `t32_lcetg_oracle` / `t32_lceinit_oracle`). The LCE curve (`tisp_lce_par`) runs from the vendor's
  block interrupts (`tx_isp_t32_blkirq.h` / `.c`, oracle `t32_blkirq_oracle`): at stream-on the three DMA
  buffers of `tisp_lce_malloc_cfg` (statistics banks 0x26400, curve 0x5a00, histogram 0x9000 B), the band
  table and the size shift bytes d6c64 .. d6c67 of `tisp_lce_init` / `tisp_lce_size_para_calc`, ISP status
  bit 8 = `tisp_lce_interrupt_static` and bit 30 = `tisp_lsf_interrupt_static` in the hard interrupt through
  the ported `lib_tisp_intp_process`, event 14 through the ported event queue to a work item that runs
  `tisp_lce_par` (`Tisp_lce_soft_t41_simd` or `_simd_v4`, `tisp_lce_write_curve`); the next bit 8 hands the
  curve to the hardware (0xc0a4). The driver's proc info counts attaches, bits 8 / 30 and events.
  TMO / ADR (`t32_ported_paths` bit 13, `tx_isp_t32_tmoblk.h` / `tx_isp_t32_tmo.c`, oracle
  `t32_tmoblk_oracle`): at stream-on `tisp_tmo_init` runs on a copy of IQ bin section 4 (11000 B, the vendor's
  tuning base + 11976) with the first gamma record: statistics DMA buffer (kmalloc 0x10000, registers
  0x7100 ..), channel record, tone buffer, adr block set, the default register refreshes and the ramY / ramV
  tables; bit 9 = `tisp_tmo_interrupt_static` (statistics, then the TMO path `tmo2fbf_input_prep` /
  `tmo2fbf_process`, or with stat byte 385 = 0 the ADR soft process up to `adr_fpga` and
  `adr_reg_write_every`), bit 31 = `tisp_tmo_fbf_interrupt_calc` (`tmo_soft_process`: stat_limit, ramY /
  ramV), both in the same block table and dispatch as LCE; `tisp_tmo_tgain_update` from the long tgain
  update; `tisp_tmo_deinit` at stream-off. `tisp_tmo_init` sets context byte 10042 (stat byte 385) to 1, so
  the TMO path runs; the ADR path needs `tisp_tmo_param_array_set` (not wired). `tisp_tmo_ev_update` is ported
  in the header but not called (the driver does not run `tisp_long_ev_update`). Proc: "tmo:" line. MSCA has no per-frame gain hook in the vendor (`tisp_long_tgain_update`
  does not call it; `tisp_msca_params_update` runs only from day/night, `param_array_set` and
  `cfg_shd`). AF and GSM (`t32_ported_paths` bits 17 / 18, `tx_isp_t32_afgsm.h` / `tx_isp_t32_afgsm.c`,
  oracle `t32_afgsm_oracle`): at stream-on `tisp_af_init` on IQ bin section 24 (800 B, the vendor's tuning
  base + 0xec30; statistics DMA buffer kmalloc 16 KiB, slots 0x18108 .., register image 0x18010 ..) and
  `tisp_gsm_init` (0x1904c), both from the vendor's module .data (AF attribute records d5c60, gain tables
  d5c90 / d6014, GSM context d6e00 .. d7e28); bit 6 = `tisp_af_interrupt_static` (event 15:
  `tisp_af_calc_process`, the focus metrics), bit 7 = `tisp_gsm_interrupt_hist` (event 16: `tisp_gsm_process`,
  zone weights), bit 63 (0x300a8 bit 31) = `tisp_gsm_irq_frmae_done`; `tisp_af_tgain_update` from the long
  tgain update. Proc: "af / gsm:" line. The total gain is `tisp_tgain`
  (default 0x10000, the vendor init gain) until the vendor AE runs in the
  driver, so with the default the first run rewrites the stream-on values and
  later runs write nothing. `t32_ported_paths` switches each wired block back
  to the old path (stream-on programming only) for device A/B tests.

## ISP OSD (openimp #336)

`tx_isp_t32_isposd.c`: libimp's ISP-drawn OSD reaches the MSCA. The isp-m0 tuning
controls 0x08000074 (mask block, 24 B), 0x080000a0 (draw block, 36 B), 0x080000a1
(OSD attribute, 32 B) and 0x080000a2 (OSD block, 20 B), set and get, call the ported
vendor setters / getters (`tx_isp_t32_msca_api.h`, `_set.h`, `_arr.h`) on the MSCA
parameter block of VI 0; the MSCA frame-done interrupt (status 0x300a8 bit 1, vendor
system irq 33) runs `tisp_msca_irq_frame_done` (`tx_isp_t32_msca_irq.h`, oracle
`t32_mscafd_oracle`) = `tisp_msca_cfg_shd(0, 0)`, which sends the pending windows,
masks and lines through the shadow-RAM port. The channel-start curve load and this
commit share the port under one lock. QEMU (openimp `tools/t32` isposd run, vendor
libimp 2.2.0 and OpenIMP): the OSD / mask / line pairs equal the vendor module's;
the QEMU model draws the pictures and masks. Not the vendor's: indexes the vendor
uses unchecked (window >= 8, line >= 20, mask set >= 3 / block >= 4, VI != 0) are
refused with -EINVAL, getters start from a zeroed block (vendor: stack garbage).
`t32_isposd_trace=1` logs requests and commits.

## ISP tuning controls (openimp #296)

`tx_isp_t32_tunctl.c` answers the libimp 2.2.0 `IMP_ISP_Tuning_*` requests on
`/dev/isp-m0` (`0xc0105467`, `{vi, dir, id, value}`) through the ported vendor
dispatchers (`tx_isp_t32_txsctrl.h` / `tx_isp_t32_txgctrl.h`): BCSH bytes,
anti-flicker, mirror / flip, module control, module ratio, CSC, CCM, gamma
(presets), statistics config, AE / AWB / AF attributes and weights, face AE /
AWB, WDR output mode, scaler level, CT trend offset, CSC-CR, HB line space,
sensor attributes, autozoom, frame-done wait; the sensor mode of mirror / flip 0x73 is queued as the
vendor's frame-done entry 5 (core +1344 / +1348) and applied after the next frame end as
`tx_isp_core_shvflip` does it (VIC 0x1a8 = 0x4444, sensor ioctl 0x2000010, VIC frame-start countdown,
then 0x4440 / 0x4410 for sensor data type 2; `t32 flip:` line of isp-m0, openimp #689); AE start EV on `/dev/tx-isp`
`0xc0045436/7`. The AE / AWB / statistics ids are bound to the per-frame AE
and AWB blocks (`tx_isp_t32_tunblk.c`: the ported `.isra` wrappers, `tisp_[sg]_*`
API and `t32_aea_*` / `t32_awb_*` block API, so a Set is read by the next AE /
AWB frame and a Get answers the live statistics and exposure state). AE and AWB
run live from stream-on (openimp #350: the AE context built by the statistics
init is no longer freed by the tisp init). Face AE (0x35, `IMP_ISP_Tuning_SetFaceAe`) runs
`tisp_ae_sepc_area` / `tisp_ae_roi_point` on the live AE (openimp #686): enable R + 1520,
face zone bounds read by `tisp_ae_weight_mean`, AE ROI window 0x17090 / 0x17094, target 10..200;
`vendor AE face:` line of isp-m0. Vendor UB kept: the face AE weight
id (0x2a, `IMP_ISP_Tuning_SetFaceAeWeiget`; third word = AE smoothing window length) is not
bounded by the vendor; a value above 221 makes the next AE frame write past the
AE state block (kernel memory corruption, the vendor module hangs as well). The other
attributes are still kept per channel and returned (not applied yet). The AF part
of the statistics config, AF weight, AF statistics and AF metrics run on the live
AF block, the statistics config's GSM zone bounds go to the live GSM block
(`tx_isp_t32_afgsm.c`). Sensor fps (`0x08000070`) stays in
`tx_isp_t32_core.c`, OSD / mask / draw in `tx_isp_t32_isposd.c`. QEMU vs the
vendor module: see CHANGELOG.

## IVDC direct mode (openimp #349)

`direct_mode=1` sends the sensor's frame channel 0 to the encoder over the
IVDC (ISP -> encoder line buffer, 0x13100000, INTC 57) instead of memory, as
the vendor module. `tx_isp_t32_ivdcdrv.c` runs the oracle-proven ports of the
vendor IVDC code on vendor-layout subdev / private objects:
`ivdc_core_ops_init` at the ISP stream-on before the sensor S_STREAM (reset, mode word 0x5c;
the vendor runs it while AddSensor; right after the sensor stream-on the T33L
IVDC soft reset never completed, openimp #509),
`ivdc_misc_unlocked_ioctl` on `/dev/misc-ivdc` (GET/SET_DIRECT, SET_PADDR,
MEM_LINE, MAX_STRIDE, SET_MEM_LINE), `ivdc_pad_event_handle` for frame
channel 0 (SET_FRAME_FORMAT: geometry; REQBUFS: DDR ring 0x30 / 0x34 / 0x38;
FRAME_STREAMON / OFF: irq mask, enable) and
`ivdc_core_interrupt_service_routine` (frame start 0x44 bit 17 completes
channel 0's next buffer). The MSCA writes channel 0 to the IVDC addresses
(Y 0x80000000, UV 0x81000000, 4096-byte lines), pushed for each queued buffer
and again at each channel-0 done; DQBUF keeps the buffer queued (libimp
queues them once). The ISP vertical flip is refused in direct mode (ported
`tx_isp_core_ops_s_ctrl`, d9014). GET / SET_FRAME_FORMAT copy the vendor's
116-byte format on every channel (ported `frame_channel_vidioc_get_fmt` /
`set_fmt`). Direct modes 2..4 (several sensors) are refused at load (mode 0).

## Custom AE / AWB libraries (openimp #2516)

`IMP_ISP_SetAeAlgoFunc` / `IMP_ISP_SetAwbAlgoFunc` work on the T32 as with the vendor module
(`tx_isp_t32_calgo.c`, shared with the T33; module parameter `t33_calgo_wait_ms`). The blocks a library gets are
those of the vendor `tisp_ae_algo_init` 0x3597c, `tisp_ae_algo_getinfo` 0x35c44, `tisp_awb_algo_init` 0x3fe90 and
`tisp_awb_algo_getinfo` 0x3fd6c, including the raw zone sums and the brightness window (`bright_min` / `bright_max`
of `IMPISPAwbInfo`, written by the library in its handle call, 0 = tuning bin). Different from the vendor:
- A get without a new statistics frame answers EAGAIN after 500 ms (vendor: ETIME after 200 jiffies).
- A result goes through the AE / AWB manual mode, the AE and AWB keep running on the statistics. The close, also that
  of a killed client, puts the state before the first result back. The vendor writes the sensor directly
  (`tisp_ae_algo_handle` 0x35dbc) and leaves the manual AWB mode on after the close.
- `cur_r_gain` / `cur_b_gain` are the applied gains also while a result of the library is in use (vendor: the measured ones).
- The WDR short frame values of a result are not used.
- Sensor 0 only. Counters: the `t32 custom algo:` line of /proc/jz/isp/isp-m0.

## Sensor flip ABI for sensor ports (openimp #898)

`TX_ISP_EVENT_SENSOR_HVFLIP` (0x2000010, `tx_isp_core_shvflip` after the
next frame end) passes `{ vinum, struct tx_isp_hvflip_par * }`: word 1 is a
pointer to `{ hvflip (0 normal, 1 mirror, 2 flip, 3 both), drop_frame,
reset }`, not the mode. The sensor writes its registers and answers
`drop_frame` (frames the VICs hold; the vendor `sensor_gc4653_t32.ko`
answers 2, `gc4653_sensor_ops_ioctl` 0x12f8). A port from an older SDK that
reads word 1 as the mode sees a kernel pointer, matches no mode, writes
nothing and returns 0: the request counts as applied but the picture does
not move. `/proc/jz/isp/*` shows the answer as `sensor frames` in the
`t32 flip:` line (0 = the sensor did not answer: check the port). Guard:
`tests/check_t32_sensor_flip_abi.sh`.

Sensor ports built outside thingino's `ingenic-sdk` package must also be
compiled with `-DSENSOR_PROC_OWNED_BY_ISP` (thingino adds it for every
open-stack build, `package/ingenic-sdk/ingenic-sdk.mk`): the driver's sinfo
owns `/proc/jz/sensor` (flat vendor files, `sensorN/` and the `<name>/`
alias). Without it `sensor_common_init` creates `jz/sensor` again and the
kernel warns `proc_dir_entry 'jz/sensor' already registered` at every
sensor load (openimp #900).

## Direct register mode (vendor `cfgMode` 0, openimp #1871)

The vendor module queues register indices instead of addresses when `cfgMode` is not 0. `tisp_rcfg_init` (tx-isp-t32.ko
0x1cbe8..0x1cc5c) sets it from the number of sensors: 0 for one sensor (word +900 of the init block is 1), 1 otherwise.
This driver serves one sensor (`T32_MAX_VI` 1, `driver/t32/tx_isp_t32_core.c`), so it always runs the vendor's `cfgMode` 0
state, and the AF, GSM, LCE and CLM init ports have only the address form. The oracle blocks `t32-afirq`, `t32-lceinit`
and `t32-clminit` pin `cfgMode` to 0 for the same reason. A second sensor needs the index form first.

## Reference module and the camera's stock module (openimp #1869)

Two vendor modules are used for T32. Naming in all texts: **3de22982** = "SDK firmware" (vendor firmware H20260618a, built
2026-06-23, kernel 4.4.94; newer than the stock, interface tag 20251107a; the reference of the binary oracles and of this
driver), **71bfc866** = "stock of the camera" (H20250902a-20260205a, kernel 3.10.14, interface tag 20241022a; the module in
the PRJ007 camera's flash). Decision: the driver stays on 3de22982; 945 of 1607 functions are identical in both (relocations
masked, `tests/t32_ref/ident_945.txt`), among them all per-frame picture arithmetic. A text may say "same as the shipped
module" / "stock of the camera" only for those functions or for a function with its own proof on 71bfc866
(`tests/t32_ref/stock_proven.txt`, guard `t32_ref_claims_1869_check`). Analysis: openimp #1869.

### Differences to the camera's stock module, kept on purpose

The T32 binary oracles (`t32_binoracle_*`, 48 blocks, N=300 per function) were run once with 71bfc866 instead of 3de22982
(own copy of the environment). 3de22982: all green except `t32-clmcsc71` (a 71bfc866-only block). 71bfc866: 22 blocks green (among them `t32-clmcsc71`),
26 red (17 with a result mismatch, 9 not comparable). A red block is the oracle model (our C with the 3de22982 data layout) against the stock
function, so most red blocks are layout (kernel struct offsets, kernel call flags, renamed or absent static symbols), not a
different result. Table of the red blocks (first mismatch, and whether the analysis `REPORT.md` of #1869 explains it):

| block | function(s) | first mismatch on 71bfc866 | explained |
|---|---|---|---|
| t32-afinit | tisp_af_init | `private_kmalloc(0x4000,0xd0)` vs `0x24000c0` (3.10 vs 4.4 GFP flags), AF buffer address form | layout (IMM class) |
| t32-afirq | tisp_af_interrupt_static, tisp_af_malloc_cfg | statistics block byte +0xe12 `0c` vs `2c` (300/300) | AF metric width, see below |
| t32-aevlist | tisp_ae_ev_list_alloc_calc | output byte `40` vs `05` (795/2100) | yes, #2574: layout of the oracle state plus one manual-exposure difference, see below |
| t32-blkmisc | tisp_awb_deinit, tisp_vic_mdma_enable, tisp_ae_algo_init | `tisp_awb_deinit` frees `awb_buf_info`, stock does not | yes: custom AE/AWB hooks, wdr print only in the SDK firmware |
| t32-ccmarr, t32-ccmset | tisp_ccm_init, tisp_ccm_param_array_set | struct word +4 of the parameter block | layout (`li 1445 => 1448`, same code) |
| t32-clmcsc, t32-clminit | tisp_clm_refresh_by_csc, tisp_clm_init | struct word +8 of `clm_info` | layout (same code) |
| t32-csc | tisp_csc_update_para, tisp_csc_api_get/_set | CSC para byte +0x24 | yes: item "CSC" (the driver already uses the stock form of `tisp_csc_api_get`, #1808) |
| t32-dispatch | tisp_ct_update, tisp_short_ev_update | stock reads register 0x40 first | yes: forced first update and per-channel state in the SDK firmware |
| t32-dnctl, t32-dnref | tisp_day_or_night_s_ctrl, _par_refresh | global `tparams` word +8, pointer arguments of `tisp_defog_dn_params_refresh` | layout / addresses; day-night gamma step: yes |
| t32-lcem, t32-lcepar | tisp_lce_wdr_en, tisp_lce_par | struct byte +0x10, lock address | layout (same code, WDR/LCE offsets) |
| t32-ldcdma | tisp_func_ldc_dma_cfg | `system_reg_write(0x20060,...)` | yes: stock has the full online LDC, SDK firmware stubs it |
| t32-subdev | tx_isp_subdev_init / _deinit | kernel struct byte +0x30 | yes: kernel wrappers (3.10 vs 4.4) |
| t32-topipc | tisp_top_ipc_set_mem_cfg | ours also writes 0x10c4 / 0x10c8 = 0x71c | yes: ipc memory exists only in the SDK firmware |
| t32-deinit, t32-event, t32-lceinit, t32-lceirq, t32-lcetcs, t32-longupd, t32-lscmf, t32-privk, t32-subdevuw | (not comparable) | global / call not found on the stock side (`lceBuffInfo`, `event_empty`, `ev_last`, `tisp_lsc_write_all_reg`, `clk_prepare`); `t32-subdevuw`: the stock function does not finish in the emulation (25 min limit) | yes: renamed or absent static symbols, LSC writers and kernel wrappers |

The four open points of #1869, settled from the stock binary (A = 3de22982, B = 71bfc866), all **kept as in the SDK firmware**:

| point | A / B | oracle | decision |
|---|---|---|---|
| `tisp_ae_get_bv` | A 0x34ebc 908 B walks 15 list entries, B 0x31e30 804 B only the ends | no binary block covers it (only the reference C of the SDK firmware) | kept: the BV read-back value can differ from stock, the exposure itself does not depend on it |
| colour temperature in `tisp_s_awb_attr` | A 0xb19a4 sets it always, B 0xac590 only when attr word 3 == 1 | no binary block (reference C only) | kept: a SetAwbAttr with a CT field can differ from stock |
| layout of the AE list calls | `tisp_ae_set_ev_list`: A `li 120`, B `li 60`; `tisp_ae_set_at_list`: A `li 30` at +1664, B `li 60` at +1604 | no T32 block; kocmp lists the immediates | kept: layout of the interface version, see the note below |
| width of the AF metric | A 0x37d04 `ext t2,t2,0x0,0x14` (20 bits, `tx_isp_t32_af.h:345`); B has another mask form (`lui t9,0xf` 0x34154, `and` 0x342c8) | `t32-afirq` red 300/300 | kept: no AF lens on this camera; bright-scene metric values can differ |

`tisp_ae_ev_list_alloc_calc` (`t32-aevlist`, openimp #2574, kept on purpose): in automatic mode both modules run the same code;
the red cases come from the oracle state, which has the step table at the 3de22982 offset (+0x6a0 / +0x6a4 per entry, stock
+0x684 / +0x688). With the table at both offsets and the manual values fed as the applied values (cache +0x240 / +0x24c) the
block runs 0 of 4200 cases red in automatic mode and 39 of 4200 (manual selectors only) against 71bfc866. The one real
difference is the manual integration time / gain: the SDK firmware clamps the stored value to [min, max] in the same call (ours,
`tx_isp_t32_aev.h:784`), the stock compares the limits with the value applied in the previous frame and hands out an
out-of-range value for one frame. Kept: the SDK firmware form never gives the sensor an out-of-range value.

### Vendor halves with the camera's libimp 1.0.5 on our module

The camera's libimp 1.0.5 (afe092fb) carries the interface tag 20241022a (= 71bfc866); our module follows 3de22982
(20251107a). A comparison whose vendor half runs libimp 1.0.5 on **our** module therefore mixes two interface versions. Not
comparable there: the AE list calls (`set_ev_list` 120 vs 60 bytes, `set_at_list` 30 bytes at +1664 vs 60 bytes at +1604),
the colour temperature field of `SetAwbAttr`, the AF statistics block (width and the statis config fields +0x2c..+0x46) and
the manual white balance gain read-back (value vs 0x10000/value). A valid vendor half needs 71bfc866 with libimp 1.0.5, or
the row is marked "not comparable".

## Not yet (S4+)

No tisp/3A, no IQ bin parsing (the bin's physical address is kept), no
image-pipeline register programming (the QEMU model does not process pixels,
so this needs a camera); the stream-on list carries the LSC block only. The channel parameter words
are the vendor's cv8001/PRJ007 values until the bin parser provides them.
Day/night, WDR, AOV/RISC-V hand-over: off (ISP OSD, IVDC direct mode: above).
Online LDC at ISP init (openimp #751): as the vendor 2.2.0 when libimp sets LDC mode 0 before
`IMP_ISP_AddSensor` (`tx_isp_t32_snapldc.c`: attribute `0xc00454ba`, IPC memory + 2 * (Y + UV),
LDC block 0x13040000 and WDMA / RDMA at `SET_ISP_IPC_MEM`); QEMU only, no picture proof (no T32 camera).

## Headers no module compiles (openimp #2183)

195 headers / includes in this directory (35011 lines) are not included by any `.c` file of the driver, directly or through another
header. Every one of them is named by a host test, oracle or tool (`git grep`), so none is deleted: they are test-only (oracle
ports of the vendor functions, the live code has its own form). The list with line counts and the first file naming each header
is `audit/test_only_headers_1228.tsv` (script, 2026-12-28); a new header that no `.c` and no test names is dead code.

## Build

```sh
make -C $KDIR M=$PWD/driver/t32 ARCH=mips CROSS_COMPILE=mipsel-linux- modules
```
against a thingino T32 kernel 4.4.94 tree. Host tests:
`make -C tests tx_isp_t32_mem_rcfg_test tx_isp_t32_vic_test tx_isp_t32_msca_curve_test tx_isp_t32_lsc_test tx_isp_t32_stats_test tx_isp_t32_front_test tx_isp_t32_tisp_test`
(`T32_IQ_BIN` / `T32_RCFG_REF` / `T32_ADD_TRACE` for the comparison with the vendor lists).

## Module parameters

| Name | Default | Meaning |
|---|---|---|
| `ae_session_keep` | 1 | a stream start goes on from the last exposure (openimp #2533, beyond vendor; T33, T20, T10 too); 0 = stock start |
| `print_level` | 1 | `isp_printf` threshold (0 info, 1 warning, 2 error) |
| `isp_memopt` | 1500 | MDNS memory ratio in 1/1000 (<= 1000 uncompressed, max 2000) |
| `driver_soc`, `driver_version` | `PRJ007`, `20251107a` | answered to `DRIVER_VERSION`; must match libimp |
| `bin_version` | `1.00` | IQ bin format version answered to `DEFAULT_BIN` |
| `t32_trace` | 1 | log every ioctl (bring-up) |
| `isp_irq`, `vic_irq` | 37, 38 | Linux IRQs of INTC 29/30 (XBURST_SOC_IRQ_BASE 8) |
| `listen_timeout_ms` | 2000 | `LISTEN_BUF` wait limit |
| `direct_mode` | 0 | 1 = frame channel 0 over the IVDC to the encoder (2..4 refused) |
| `ivdc_mem_line`, `ivdc_mem_stride`, `ivdc_threshold_line` | 0, 3840, 0 | IVDC DDR ring lines (0: half the picture), ring stride (modes >= 2), threshold line (0: half) |
| `ivdc_test_reset_timeouts` | 0 | test hook (writable): the next N IVDC soft-reset waits time out (1 s each; 2 = this stream-on fails with -110, #756) |
| `ivdc_irq` | 65 | Linux IRQ of the IVDC (INTC 57) |
| `ivdc_trace` | 0 | debug: 1 prints every IVDC register write and step at KERN_EMERG (console), openimp #509 |
| `lsc_ct` | 5000 | colour temperature for the LSC mesh at stream-on |
| `bringup_ae` | 0 | 1 = bring-up exposure controller (not the vendor AE) |
| `bringup_target` | 64 | its target mean histogram bin (0..255) |
| `t32_ported_paths` | 1 | 1 every wired per-frame block on its ported path, 0 all on the old path, else mask: bit 1+n = block n (0 DMSC, 1 YSP, 2 CDNS, 3 YDNS, 4 SDNS, 5 MDNS, 6 DPC, 7 GIB, 8 RDNS, 9 AE, 10 LSC, 11 LCE (with the block interrupts 8 / 30), 12 TMO (with the block interrupts 9 / 31), 13 AWB, 16 AF (bit 17, interrupt 6), 17 GSM (bit 18, interrupts 7 / 63), 18 LSC ct mesh (bit 19, interrupt 36, with 10 and 14); RDNS off = not programmed at all, as before) |
| `tisp_tgain` | 0x10000 | total gain for the per-frame refresh until the vendor AE runs (test aid) |
| `ldc_irq` | 46 | Linux IRQ of the LDC / isp-m1 (INTC 38), read-only (`tx_isp_t32_snapldc.c:89`) |
| `t32_isposd_trace` | 0 (`0644`) | 1 = log every ISP OSD request and every MSCA OSD commit (`tx_isp_t32_isposd.c:64`) |

All parameters except `print_level`, `listen_timeout_ms`, `lsc_ct`, `bringup_*`, `t32_trace`, `t32_ported_paths`, `tisp_tgain` and `t32_isposd_trace` (`0644`) are read-only (`0444`); the vendor glue names (`clk_name`, `isp_clk*`, `isp_cache_line`, `isp_ch0_pre_dequeue_time`, `atlas_open`, `zeratul_open`, ...) are accepted so that the vendor glue module line loads (read-only, no effect on the driver behaviour). The T33 module (`tx-isp-t33.ko`) reports `PRJ008` as `driver_soc`; see `driver/t33/README.md`.
