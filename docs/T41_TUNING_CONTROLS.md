# T41 tuning controls (isp-m0, envelope `{channel, is_get, id, ptr}`)

Controls added on top of the AE/AWB/BCSH/flip set. Stock reference:
`tx_isp_core_ops_s_ctrl` / `g_ctrl` of the vendor `tx-isp-t41.ko`; the wire
structures below are what that module copies from user space. OpenIMP builds
them (`src/t40/openimp_p3_controls.c`); the vendor libimp 1.2.5/1.2.6 sends a
different CCM/CSC payload (Q10/10-bit words, 12-word CSC) than this kernel
reads (Q16 words, 92-byte CSC table), so for those two the module follows the
kernel, not the library.

| id | function | wire | notes |
|---|---|---|---|
| 0x08000072 | Set/GetModuleControl | u32 key | 25-bit TOP bypass word, 1 = bypass. Bits kept: the upper 7 reserved bits. Accepted: LSC 1, DPC 4, ADR 7, CCM 9, GAMMA 10, DEFOG 11, MDNS 13, YDNS 14, BCSH 15, YSP 17, SDNS 18; a key that changes any other bit gets -EOPNOTSUPP. A bit that differs from the calibrated bypass byte is an override that the modules' own calibration restore keeps (`t41_modctl_mask/value`). MDNS leaves bypass only when its buffers exist. DEFOG may only be bypassed (clearing bit 11 gets -EOPNOTSUPP: the per-frame defog algorithm is not recovered and the block stays bypassed since init). |
| 0x08000025 | Set/GetGammaAttr | u32 type + u16[129] (264 B) | type 0 = exposure-driven calibration curve, 1 sRGB, 2 Rec709, 3 HDR, 4 user (points <= 4095). Types 1..4 fix the curve (strength 255, tone worker leaves it alone); get returns the stored request with the live curve. |
| 0x08000080 | Set/GetCCMAttr | u8 manual, u8 sat, 2 pad, s32[9] Q16 (40 B) | ManualEn replaces the selected matrix with the rounded Q10 user matrix; SatEn = 0 skips the saturation transform. Where it goes follows stock tisp_s_ccm_attr (0x6c71c, openimp #2153) by top_bypass bit 15 (BCSH) / bit 9 (CCM): both on: CCM gets the user matrix, BCSH the identity with the user's flag bytes (applied once); CCM bypassed: BCSH gets it; BCSH bypassed: CCM gets it; both bypassed: CCM stores it, -1. Both on returns 0 (stock -1, beyond vendor). |
| 0x08000096 | Set/GetISPCSCAttr | s32 version + s32[9] RGB->YUV Q16 + 2 byte words + s32[9] YUV->RGB Q16 + 2 words (92 B) | versions 0..5 presets (BT601 full/limited, BT709 full/limited, BT2020 full/limited), 6 = user table. Re-programs the CSC registers and refreshes CCM, BCSH and (with t41_clm=1) the CLM CSC parameters (openimp #2153). |
| 0x080000a4 | Set/GetModule_Ratio | 16 x {u32 en, u8 ratio} | SINTER, TEMPER as before; DRC (scales the ADR strength fields from the pristine copy), DPC (long-bank thresholds). DEFOG is still -EOPNOTSUPP for a non-neutral request. |
| 0x08000023 | Set/GetAeExprInfo | 232 B | additionally: AeMode (freeze), manual integration time (lines or microseconds, unit field) and manual analog gain (x1024), sensor digital gain cap (accepted and reported; the open AE only allocates the sensor analog gain). Manual sensor/ISP digital gain and minimum caps stay -EOPNOTSUPP. |

| 0x08000077 | Set/GetAutoZoom | s32 en[3], left[3], top[3], width[3], height[3] (60 B) | input crop window per output (stock `tisp_s_autozoom_control`); enabled windows outside the sensor are -EINVAL. Streaming outputs are only reprogrammed with `t41_msca_cfg_update=2` + `stop_disable=1` and output <= 768x432, otherwise stored for the next start. Branch `claude/t41-zoom-mask`, see `driver/t41/README.md` "MSCA zoom, mask and scaler level". |
| 0x08000074 | Set/GetMaskBlock | u8 chx, pinum, en, pad, u16 top, left, w, h, s32 type, rgb, yuv (24 B) | 3 x 4 blocks, written through the MSCA shadow port like stock `tisp_msca_set_mask`; same live/stored rule. GET reports en 0 (stock). |
| 0x080000a6 | SetScalerLv | u8 chx, s32 mode, u8 level (12 B) | FIXED_WEIGHT / FITTING_CURVE level 0..128 (`0xf0708 + ch * 8`); the level is kept across reloads (stock drops it). Same live/stored rule. |
| 0x08000016 | Set/GetAwbConvergeStep | u32 awb_step[5] (20 B) | native AWB params: step 0 (1..15, else -EINVAL) at +0xcd6, steps 1..4 at +0x0c..+0x18 (stock `tisp_awb_set/get_converge_step`). Used by the open AWB. |
| 0x08000015 | Set/GetAwbCtTrendOffset | u16 thres_hm, thres_lm, 3 x {u32 rgain, bgain} (28 B) | native AWB params +0xc0c/+0xc10 and +0xbf4..+0xc0b, AWB refresh flag set (stock `tisp_awb_api_set/get_ct_trend_offset`). |
| 0x08000028 | Set/GetAeConvergeStep | u16 ae_step[4] (8 B) | AE params +0x664/+0x668 (u32) and +0x75c/+0x75e (u16) like stock `tisp_ae_set/get_converge_step`; a zero step is -EINVAL. Only the recovered stock AE (`t41_safe_ae_controller=0`) reads them; the default bounded AE keeps its own step (stored value). |
| 0x08000038 | GetAeEvList | u32 enable, pad, u64 ev[15] (128 B) | EV knots of the AE params (+0x5d0), the table the open AE target interpolation uses; enable reported as 1 (stock: uninitialised stack). |
| 0x08000039 | GetAeAtList | u32 enable, pad, u64 at[15] (128 B) | target luma per EV knot (AE params +0x76e, u16), as above. |
| 0x08000063 | Set/GetTmoCurve | u8 transfer_flag, u8 id, u16 value[201] (404 B) | curve id 0..9 of the TMO params (the curves the per-frame TMO map interpolates); values > 8191 or id >= 10 are -EINVAL. Set takes effect at the next mapped frame (stock rebuilt the TMO registers at once). GET uses the caller's id (stock read it from uninitialised stack). |
| 0x08000000 | Set/GetStatisConfig | AE 24 B, AWB 20 B, AF 28 B (72 B) | record at `tisp_tattr`+568 (stock defaults). SET: an enabled AWB part moves the AWB zone grid through the native AWB (location check, -EBUSY for a geometry change while streaming); the AE histogram thresholds and the AF part are stored only (stock reprogrammed the global-statistics block from an uninitialised buffer; no AF on this build). Enables > 1 are -EINVAL. |
| 0x08000091 | WaitFrameDone | u32 timeout, pad, u64 cnt, u32 irqtype, pad (24 B), get | waits for the next ch0 frame done (`isp_frame_done_wait`) and returns the frame counter; as stock the timeout is in jiffies (10 ms at HZ=100); beyond stock a timeout returns -ETIMEDOUT and a signal -ERESTARTSYS (stock returns 0 for both), the counter is filled in every case; capped at 60 s; runs without the tuning mutex. Frames are only counted while channel 0 runs: a streamer that stops its main channel when no client is connected (the application) makes every wait time out. |

Not routed yet (-EOPNOTSUPP): WdrOutputMode (0x08000054). Not implemented (-EPERM): GetAeBv (0x080000b3) and GetAEFlickerFlag (0x0800003a): both report vendor-AE internal state (BV from the stock AE zone math, the stock flicker detector) that the default open AE does not maintain.

## Running mode and night start (openimp #1113)

- `SetISPRunningMode` (0x08000071) stages the mode (tuning+24) and a pending switch (core+468 = 1); the next frame
  applies it through the open day/night switch: CSC fill, TOP module bypass of the selected bank (`t41_dn_top`) and
  the bank copy + module refresh work item (`t41_dn_bank`, steps listed in the parameter description).
- `IMP_ISP_StartNightMode` (ISP-device ioctl 0xc004542e, before the sensor stream) stores the night-start word 10.
  `ispcore_core_ops_init` then hands the night running mode to `tisp_init` (config+124 = 1). Stock runs
  `tisp_day_or_night_event(ch, 0, 1, 0)` there. With the event-18 callback quarantined (`t41_safe_tuning_events`,
  default 1) its lifted module refreshers are used nowhere else, so `tisp_init` only sets `day_night[ch] = 1`, and
  `isp_core_tunning_open` turns the night-start word into tuning+24 = 1 plus a pending switch: the first frame
  applies the night mode through the same open switch as a runtime `SetISPRunningMode(NIGHT)`. With
  `t41_safe_tuning_events=0` the stock call is kept.
- StartNightMode while the stream already runs (openimp #1115): the word 10 shares core+468 with the per-frame
  pending word. Like stock it waits for the next first tuning open; until then the per-frame apply reads it as idle
  (`t41_dn_pending_word`, tx_isp_t41_devioctl.h), so the running stream is unchanged and nothing is logged per frame.

## /proc/jz/isp/isp-w02 and the VIC error counters (openimp #1112)

`cat /proc/jz/isp/isp-w02` prints the stock text: `vic index: N  vic mux: 0xM`, the frame / status counters
`(vic+0x1d0, +0x1d4, +0x1d8, +0x1dc), (+0x1e0, +0x1e4)` and `sum, e0 .. e12`, the 13 VIC error words of the stock
`vic_err` block (libt41-firmware 1.2.5 .bss 0x38). The VIC interrupt counts each error bit like stock: bit 10 e0,
14 e1, 18..24 e2..e8, 28 e9, status-1 bit 3 (dma chid ovf) e10, bit 9 (frame asfifo ovf) e11, every other bit of
0xfffffe00 e12. Guard: tests/t41_vic_err_check.py.

## WDR soft output (openimp #1109)

`tisp_wdr_softout_reg_refresh` is a readable re-lift of the stock function (driver/t41/tx_isp_t41_wdr_softout.h):
wdr_lce_para from the five luma values and par u16 284/252, then the soft output / fusion tables streamed into the
table port 0x50314 (T41 writes every table word into that one register, unlike T32's register range), 0x50310 /
0x50410 / 0x50414 / 0x50418 and 0x6040. Host oracle: `t41_wso_oracle_host` (48 cases, fixtures generated by
tools/gen_t41_wso_oracle.py from the stock function run in unicorn). WDR is off in the default T41 configs; no
device proof with a WDR sensor mode yet.
