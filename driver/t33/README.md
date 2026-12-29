# Open T33 (PRJ008) TX-ISP driver

Planned, not a release gate. Step 1 of the T33 plan (issue Lu-Fi/openimp#383).

The T33 shares the T32 ioctl ABI, register map and interrupt layout, so this
directory builds `tx-isp-t33.ko` from the `driver/t32` sources with
`-DTX_ISP_T33`. Each `tx_isp_t33_*.c` only includes its `../t32` counterpart;
the per-SoC constants are in `../t32/tx_isp_t32_soc.h`:

| Item | T32 (PRJ007) | T33 (PRJ008) |
|---|---|---|
| DRIVER_VERSION / DEFAULT_BIN SoC string | PRJ007 | PRJ008 |
| DEFAULT_BIN buffer (`IMPISPBinInfo`) size / version / soc offset | 880 / 863 / 871 | 880 / 863 / 871 (what the camera libimp 2.0.2.1 reads; the header suggests 856) |
| Clocks | div_isp, div_isps, div_ldc, div_ispa, div_vpu + mux_* parents | no div_isps, no mux_*; parents on the dividers, gate_ldc / gate_vpu |
| Sensor subdev offsets (kernel) | 4.4.94: notify 0x98 | 3.10.14: notify 0x94 (miscdevice 4 bytes shorter) |
| ISP / LDC / VPU clock | 200 / 588 / 500 MHz | 350 / 357 / 340 MHz |
| Block programming | direct writes, one stream-on list (LSC) | one register list per block, started at stream-on |
| Interrupts | masked at probe | no ISP access before the first open; list-done word 0x300c0 used |

Both modules accept the vendor glue parameters (`clk_name`, `isp_clk`, ...,
`direct_mode`, `ivdc_*`). The T33 module implements IVDC direct mode
(`direct_mode=1`, as the T33L vendor glue loads it: `ivdc_mem_line=1080
ivdc_threshold_line=800`): `../t32/tx_isp_t32_ivdcdrv.c` with the ported
IVDC code (openimp #349), shared with the T32 module. In direct mode top
0x100 is 5 (4 buffered) and channel 0 has the stride 0x1000, as the vendor's
`tisp_top_init` / `tisp_msca_t33_ctrl_reg_write`; both channels then start
on the vendor list path (MSCA list 23), so a later list 23 run (ISP OSD, mask,
draw) keeps them running (openimp #680).

Evidence: the ioctl numbers and payload sizes the T32 driver serves are all
issued by the T33 2.0.2.1 libimp with the same values; 279 public typedefs of
the T32 2.2.0 and T33 2.0.2.1 headers have the same size except
`IMPISPBinInfo`, `tisp_bin_attr_t` and `IMPEncoderKernEncOut`.

QEMU (`-M ingenic-t33`, t33l, cv2005, vendor T33 kernel; openimp #384): the
vendor libimp 2.0.2.1 runs ISP open, sensor, FrameSource frames and the full
teardown on this module; DRIVER_VERSION `PRJ008` / `20251107a` and the clocks
match the vendor module. Register lists (openimp #388): the T33 programs its
blocks through one register list per block (`../t32/tx_isp_t32_rcfg33.h`);
done so far: top (list 33), CSC (13), CDNS (21), CSCCR (22), and in the
fixed module layouts of `../t32/tx_isp_t33_blk.h` BLC (4), YDNS (17) and SDNS
(20), each equal to the vendor module's list word for word in QEMU. The PRJ008 IQ bin walk uses
the T33 payload rules; T32 block code runs only on sections of the T32 size.
Later (openimp #388/#389, QEMU with `-icount`): all block lists, AE/AWB and
the per-frame list refresh equal the vendor's per frame, including the rerun
counts. IVDC direct mode: the vendor libimp 2.0.2.1 encodes H.264 from the
IVDC (DQBUF frame type 3), IVDC register sequence equal to the vendor
module's except the DDR ring address. FrameSource input crop (vendor
format words 13..17) reaches the MSCA list 23 as the vendor's. rmmod writes no ISP register while the
ISP clock is off (as the vendor module). Not tested on a camera.

RAW snapshot and LDC (openimp #491, `../t32/tx_isp_t32_snapldc.c`): `0xc004548e` / `0xc004548f`
(raw WDMA, MSCA channel stop / restart), the online LDC requests `0xc00454b9..bb` and the
`/dev/offline_ldc` misc device (LUT memory, one job on the ISP LDC at 0x27000, IRQ `isp-m1`) answer as
the vendor module in QEMU (apitest t33f1, t33l1, t33drv). Online LDC at ISP init (`../t32/tx_isp_t33_ldc.h`): after LDC mode online the module programs list 25, the IPC LDC memory and the LDC/WDMA/RDMA addresses as the vendor (QEMU: the 50 vendor writes equal).

Tuning controls (`/dev/isp-m0` 0xc0105467, openimp #389): the T32 dispatchers
(`../t32/tx_isp_t32_txsctrl.h:297`, `txgctrl.h:177`, glue
`tx_isp_t32_tunctl.c` / `tx_isp_t32_tunblk.c`) are built into this module.
The vendor T33 dispatcher (`isp_core_tunning_default_ioctl` 0x1aea8,
`tx_isp_core_ops_s_ctrl` 0x18170, `tx_isp_core_ops_g_ctrl` 0x19dfc of the
vendor module) serves the T32 id set minus 0x9b (BCSH RGB offset: no
`tisp_s/g_coefft_wb` call). The AE / AWB / statistics ids run on the live T33
AE / AWB blocks (`tx_isp_t33_aec.c`, `tx_isp_t33_awbc.c`: the vendor-layout
ae_cache / stAeInfo and awbInfo / stAwbStatBuff blocks since wiring groups
10a / 10b, the AWB run state in the T33 layout via `T32_AWB_SO`; an AWB start
gain goes to list 7). The AWB attribute ids (only-read, weight get / set) and
the CCM get run the oracle-proven attrAWB glue. The AE 5-bin histogram bounds of a
new AE context come from the statistics config (vendor
`tisp_ae_hist_last + 0x414`). Mirror / flip 0x73 (openimp #669): the ISP output flags go to the MSCA (tx_isp_t33_osd.c); the sensor mode (IMPISPHVFLIPAttr sensor_mode) is queued as the vendor's frame-done entry 5 (T33 layout +1340 / +1344, block hvflip) and applied after the next frame end as `tx_isp_core_shvflip` does it (VIC control 0x4444, sensor ioctl 0x2000010; `t33 flip:` line of isp-m0). Mask / draw / OSD ids (0x74, 0xa0..0xa2) are
stored and read back as the vendor's, not drawn (no MSCA OSD path yet); AF ids
answer the stored weight / zeros (no AF block). QEMU apitest with the OpenIMP
libimp: 255 PASS / 16 FAIL on this module, 254 / 17 on the vendor module, no
FAIL of this module that the vendor module passes. With the vendor libimp
2.0.2.1 four /dev/tx-isp commands are still missing (G_REGISTER, frame drop
set / get, internal channel attribute; openimp #429).

LCE / LSF per frame (openimp #444, `../t32/tx_isp_t33_lcepf.h`, glue in
`../t32/tx_isp_t32_hw.c`): the vendor's system irq 8
(`tisp_lce_interrupt_static`: statistics part from 0xc088, list 37 slots 4 /
5, curve half copy, list 16 slots 0x19 / 1 and start, list 37 start word and
start when 0x25040 reads 0), irq 30 (`tisp_lsf_interrupt_static`: histograms
or curves, then event 0xe) and event 0xe (`tisp_lce_soft_process` with
`Tisp_lce_soft`: per zone threshold search, histogram clip / ramps, cdf,
adjust, converge; the new curve into curve buffer half 2), with the lceInfo
state of `tisp_lce_init` in the vendor's layout and `tisp_lsf_write_curve`.
Host oracle `tests/t33_lcepf_host.sh` (Unicorn, vendor instructions vs ours):
the whole lceInfo block, section, curve buffer, lists, register reads, list
starts and events equal. QEMU (`-global ingenic-isp.x-int-extra=0x40000100`
raises irq 8 / 30 with each frame end): list 16 runs once per frame and list
37 once, as with the vendor module. Not ported: `tisp_lce_ev_update` (EV
changes), the tuning API set / day-night switch of the LCE section.

LCE / LSF EV update (openimp #500, `../t32/tx_isp_t33_lceev.h`): on each AE
EV change with the LCE not bypassed, `tisp_lce_ev_update` (BV / EV words,
LSF-mode curve slot, `tisp_lce_bin_para_update`, EV or BV interpolations,
`tisp_lce_gausswgt_calc`, `func_lce_para_update` with its lceInfo list
mirror, lists 16 / 37 words, list 16 enable) under the irq 8 lock; the
next irq 8 starts the lists. Oracle `tests/t33_binoracle/lceev.conf`
(init + EV chains and poked lceInfo blocks vs the vendor instructions).
`tisp_lce_switch_para` (day / night) is ported and proven by the same oracle
but not called: the module has no bin switch path yet (openimp #504).

BCSH list 18 writers (openimp #507): the vendor writes the list only from
`tisp_bcsh_init`, the API setters, `tisp_bcsh_ev_update` and
`tisp_bcsh_ct_update` (each time the whole list from the whole block state;
with the list DMA busy `tispBcshRefresh = 2` and `tisp_bcsh_irq_frame_down`
writes the same words at the next frame done). `tisp_bcsh_switch_para`
(day / night bin switch) changes the block state only. The EV / CT updates
run only while the top bypass word has bit 0x4000 clear (PRJ008 day
0x00e00008: they run; night 0x00e4c098: they do not). So after a switch to
night list 18 keeps the last day words (the day section at the EV / CT of
the last update before the switch), and after a switch back the day words
return with the first EV update that passes the hysteresis `sec + 0x64` or
the first CT update that gives a new matrix. Ours does the same
(`t33_bcsh_switch_para` returns 0 = nothing to commit); oracle
`tests/t33_binoracle/bcshlist.conf` (switch / EV / CT update sequences vs
the vendor instructions, EV and BV mode, calc modes 1 and 2).

IQ bin append data (`tx_isp_t33_append.h`, oracle `tests/t33_binoracle/append.conf`): behind the 28 sections a
PRJ008 bin may carry records `APPEND_<block>`; as the vendor's `tisp_bin_append_data_parse` the driver takes
`APPEND_LDC` (80 LDC parameter bytes, returned by the LDC ioctl 0x5000008) and `APPEND_LSC` (further mesh
tables for LSC section 7) at every bin load and day / night switch. MIPI stream-on is the vendor's
`mipi_phy_stream_on` (`tx_isp_t33_mipi.h`, oracle `mipiphy.conf`).

Build (3.10.14 kernel tree):

    make -C $KDIR M=$PWD/driver/t33 ARCH=mips CROSS_COMPILE=mipsel-linux- modules

A T33 camera kernel uses `CONFIG_CPU_MIPS32_R2` (vermagic `MIPS32_R2`); build
against a 3.10.14 tree configured like the camera kernel (MIPS32_R2,
preempt, `__isvp_goat_1.0__`), which gives the camera's vermagic. The T32 module built from these sources is
unchanged (identical `.text` and strings).

## Gain blocks after a stream restart (openimp #1454, beyond the vendor)

The vendor module rebuilds the gain-dependent blocks at the first-frame gain 0x10000 at every
stream start but remembers the last AE total gain across streams (`tgain_old`), so a stream that
stays on the gain the previous one ended on never refreshes them (2x parameters at 1x gain: sharper,
more denoising, darker). This module invalidates that memory at stream-on (`tx_isp_t33_evlast.h`):
the first AE event of a stream always reaches the blocks. `tgain_keep=1` (module parameter, also
writable at run time) restores the vendor behaviour from the next stream start on.

## Custom AE / AWB libraries (openimp #805, beyond the vendor)

`IMP_ISP_SetAeAlgoFunc` / `IMP_ISP_SetAwbAlgoFunc` work on the T33 with this module
(`tx_isp_t33_calgo.c` = `../t32/tx_isp_t32_calgo.c`). The vendor module has no
algorithm behind the library commands (core commands 0x1000014..0x100001b fall
to the default forward and answer 0, so a vendor library spins on zeros). Here
a library get waits for the next AE / AWB statistics frame (`t33_calgo_wait_ms`,
default 500 ms, then EAGAIN), the info carries the live statistics and exposure
/ gains, and a result (change != 0) sets the AE exposure info manual mode or the
AWB manual mode; the close restores the previous state. Counters: the
`t33 custom algo:` line of /proc/jz/isp/isp-m0.

## Which vendor module a T33 address belongs to

| Reference | Where it is used | How to recognise it |
|---|---|---|
| `tx-isp-t33.ko` md5 `3028d4ac` (stock flash of the T33L board) | **the reference** for new work: the oracles (`tests/t33_binoracle`) and comments that name `3028d4ac` or "T33 ko" | function addresses as in `objdump` of the file |
| the module of the Ghidra project (`H20260309a-0310a`) | older comments, addresses `0x10000` and more above those of `3028d4ac` | named "Ghidra" or "recovered C" |
| SDK 2.1.0 (`PRJ008`) | clock rates, the bounded wait for the register list at stream-on | named "SDK 2.1.0" / "PRJ008" |

A register sequence is checked with `objdump`, not with the decompiled C: the decompiler merged two writes of the T32
soft reset (0x17810) into one. (openimp #2184)
