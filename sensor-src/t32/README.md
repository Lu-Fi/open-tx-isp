# gc4653 T32 (PRJ007) sensor port

`gc4653.c` is the T32 port of the gc4653 sensor driver (module `sensor_gc4653_t32.ko`, board
`prj007_t32nq_gc4653_eth`). Build out of tree against the T32 kernel with
`-DSENSOR_T32_PORT -DSENSOR_PROC_OWNED_BY_ISP` (see `Kbuild`, `K200` = the PRJ007 sensor header dir).

Vendor-equal since openimp #923 / #924 (Tassadar SDK PRJ007 gc4653.c, identical in 2.0.0 and 2.1.0):
- stream-on / stream-off register lists (:449 / :463) and state back to INIT at stream-off (:986), so the
  MIPI output stops at stream-off and starts again with the next enable (#923).
- integration time `vts - 8`, minimum 2 in linear mode (:1166, :736); analog gain table up to 75.83x
  (:102-131), max again 409249, no sensor digital gain (#924).
- analog gain ceiling 32x (`again.max` 327680), as the PRJ007 module's own vendor ko (H20260122a, md5 ca291442:
  `gc4653_alloc_again` clamps at 0x50000, the same table rows up to index 0x14); the SDK source's 75.8x let the AE
  run 2.4x more gain than the vendor stack in the dark light box (openimp #1321).

- timing as the PRJ007 module's own vendor ko (H20260122a, md5 ca291442, openimp #1336): MCLK 24 MHz (`gc4653_g_chip_ident`
  .text 0x8ec), MIPI 864 Mbit/s, linear init list = vendor `.data` 0x1e4 (140 writes: 0x0326/0x0336 = 0x6c, VTS 1500,
  0x02c3 = 0x20, HTS 1600, no 0x0277/0x0276/0x0059 tail), 30/1 fps base window, total 1600 x 1500, set_fps with sclk
  1600 * 1500 * 30 and hts = 0x0342[3:0] 0x0343 (.text 0x1168-0x12a0), 1..30 fps. Before, the port ran the T40-derived
  timing (27 MHz requested = 26.67 MHz from mpll 800, MIPI 648, 25 fps, 3000 x 1920): VTS 1920 / IT max 1912 at 25 fps
  instead of the vendor's 1800 / 1792. The WDR (DOL) mode keeps the SDK values (the vendor ko has no WDR list).
- window of the unflipped picture written after the init list (openimp #2577, not in the vendor ko): the soft reset keeps
  0x0347 / 0x0a73 from an earlier mirrored session.

Guards: `tests/check_t32_gc4653_port.sh`, `tests/check_t32_gc4653_window.sh`.
