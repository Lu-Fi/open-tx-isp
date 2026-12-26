# Ingenic T30 ISP Recovery

Current state (2026-11-14): T30 is a gate SoC of RC3 and Release 1, device-tested
on the T30X lab camera (SC4236); the status row is in the repository `README.md`
and the history in `CHANGELOG.md`. The "Validation boundary" section below is the
earlier (August 2026) state of the recovery and is kept for the record. Since
2026-11-13 the module is built at `-Os` by default (`TX_ISP_T30_OS=y`, #274;
`TX_ISP_T30_OS=n` builds the `-O0` reference used by `tests/t30_optdiff` and for
bisecting an `-Os`-only fault; see `docs/SIZE.md` and `tests/README.oracles.md`).
Checks without a camera: `make -C tests check` (`t30_*` host tests and the
`t30_lift_oracle` against the vendor module, which needs `T30_OEM_KO`) and the QEMU
programs in `tests/t30_qemu/`.

This directory contains the first rebuildable T30 TX-ISP recovery baseline for
the Jooan F2T T30X/SC4236 Linux 3.10.14 target. It was reconstructed from the
OEM `tx-isp-t30.ko` with SHA-256
`129193bea06400df5511b8d8cec527b2857be88f03a3c8e5e9efc3bcf11b96b4`.
The Binary Ninja whole-binary export used by the recovery has SHA-256
`887f3dea6843144369dbb57375903b531a50a42a2c9dc8ad166dd0cec2521051`.

The automated run emitted all 846 candidates. Of those, 836 compiled in
isolation and 44 were normalized matches. The generated whole-driver seed did
not initially compile. Manual type, storage, linkage, dispatcher, and API
repairs now produce the canonical `tx-isp-t30.ko` module without compiler or
modpost errors.

## Build

Build against a compatible Thingino T30 Linux 3.10.14 output:

```sh
ROOT=/path/to/thingino/output/jooan_f2t_t30x_sc4236_eth-3.10.14-uclibc
KDIR="$ROOT/build/linux-<revision>"
CROSS="$ROOT/per-package/ingenic-sdk/host/bin/mipsel-linux-"

make -C "$KDIR" M="$(pwd)/driver/t30" \
  ARCH=mips CROSS_COMPILE="$CROSS" modules
```

Expected artifact:

- `driver/t30/tx-isp-t30.ko`

## Recovery audit

`audit/reconstruction_audit.*` records the automated run before manual repair.
It identified 10 stub candidates and 11 collapsed candidates in isolation.
`audit/binary_audit.*` is the authoritative post-repair audit of the recovery
baseline before the shared-library refactor. At that checkpoint, using the
repository's standard thresholds, it reports:

- 847 OEM and 858 recovered function symbols
- 824 direct or explicitly mapped matches
- 0 stubs
- 0 collapsed functions
- 23 OEM-only and 34 recovered-only symbols

`audit/replacements.json` documents the one-to-many setter comparison. The
recovered build keeps the gamma, system-table, and AE-weight handlers as called
functions while the OEM compiler folds their instructions into
`apical_isp_core_ops_s_ctrl`. Instruction-count parity is only a structural
triage signal; it is not a claim of semantic or byte-for-byte equivalence.

The repair pass also:

- restored the NCU and ISP-core pad-event jump-table routes
- restored all reachable IRQ cases in `ispcore_interrupt_service_routine`
- reconstructed the collapsed firmware command processor
- corrected the CMOS integration-time guard and HDR-table addressing
- replaced the decompiler's `.text` address-building inline assembly with
  direct source-backed sensor-event dispatch
- removed the two unexpected modpost dependencies introduced by model output

## Shared-library refactor

The T30 module now links thin adapters for behaviorally common subsystems:

- `tx_isp_t30_sinfo.c` supplies the T30 sensor-object offsets to the checked
  shared registry and owns the six exports consumed by matching sensor modules.
- `tx_isp_t30_subdev.c` supplies the legacy pad layout and graph-table offset
  to the shared endpoint and remote-event resolvers.
- `tx_isp_t30_math.c` preserves the SDK's public/private Apical symbol names
  while delegating log2, exp2, roots, fixed-point arithmetic, and modulation
  to host-tested common helpers.
- `tx_isp_t30_frame.c` supplies the T30 queue/state offsets to the shared
  68-byte frame-buffer ABI and state-flag policy.
- `tx_isp_t30_exports.c` owns the reviewed OEM sensor-module export surface
  instead of scattering export policy through the recovered source.

The recovered registry candidates remain under a build-time guard for audit
provenance, but they are no longer linked. This removes their malformed lock,
procfs, count, and slot logic, reduces linked BSS by roughly 49 KiB, and makes
registry allocation failure unwind the platform driver and device. The remote
event entry point now preserves and forwards its pad, event, and data arguments
instead of calling the recovered one-argument stub. Link teardown now uses the
shared endpoint detach primitive, preserves the link-state word, updates the
one-byte pad states, and returns the OEM success value.

The math extraction uses the GPL T30 SDK source where it is available and the
matching OEM object for the remaining Apical routines. It fixes the recovered
`sqrt32`/`sqrt16` candidate tests and the zero-returning `line_offset`, while
mapping identical log2, exp2, multiply, and divide algorithms onto the generic
math library. Pair/scaled/equidistant modulation is now one common pure
implementation. The original recovered bodies remain behind a build guard for
audit provenance but are not linked.

The frame adapter restores the SDK's ERROR-to-DONE fallthrough. The recovered
body lost the ERROR bit carried in a MIPS branch delay slot, so error buffers
were reported only as done. Raw T30 frame-event values now use the common
get/set/stream/queue/completion names; T30-only free-buffer and set-banks
events remain explicitly generation-qualified.

The resulting module exports the same 27-entry ABI as the OEM T30 module. The
matching SC4236 module has no unresolved `private_*`, `tx_isp_*`, log2, or exp2
dependency after comparison with that export table. The initial recovery
artifact exported only the four sensor-registry entry points.

The recovered state layout no longer allocates address-named 16 KiB objects.
The OEM symbol map proves that the `g_abs_50c*` references are fields inside
the single 12,240-byte `__fw` object and that the `data_4cc*` references are
bytes inside the 60-byte `stab` object. Mapping those references back to their
real backing objects reduces linked BSS from 362,608 bytes to 34,720 bytes.
That is 44 bytes above the OEM module's combined 34,676-byte `.bss + .sbss`
footprint. `check_storage.sh` rejects new synthetic 16 KiB objects,
address-named static storage, and inline address-building assembly.

The Apical MMIO functions now live in `tx_isp_t30_io.c` and follow the SDK's
`system_io.c` raw-access implementation. The shared fixed-region allocator
replaces the recovered probe-time null dereference with the SDK's twenty-node,
4 KiB-aligned first-fit policy. Its pure core is host-tested for validation,
alignment, splitting, exhaustion, descriptor reuse, invalid frees, and
adjacent-block coalescing; the T30 adapter owns the kernel mutex and reserved
memory lookup.

## Tuning controls (`tx_isp_t30_tuning_ctl.h`)

The lifted `apical_isp_core_ops_g_ctrl` / `s_ctrl` lost most of their switch arms:
inline jump-table cases came out as `-ENOSYS` or fell into the default branch,
so most libimp getters and a few controls never reached the firmware state
(Lu-Fi/openimp#177). The missing arms are plain C in `tx_isp_t30_tuning_ctl.h`,
included into the recovered file and asked first by the tuning ioctl (the lifted
switch only sees what the handlers do not serve):

- getters: anti-flicker, WB (mode and gains), WB statistics, AWB/AE weights, AWB/AE/AF
  histograms, RGB coefficients, AE strategy/compensation/ROI, exposure (`Expr`), EV,
  max again/dgain, highlight depression, gamma, calibration tables, flip, colour effect,
  brightness/contrast/saturation/sharpness, scene mode, WDR switch (CUSTOM_WDR, openimp #270);
- controls: sensor FPS, running mode (day/night), firmware freeze, WB attribute,
  weights/histograms/coefficients, highlight depression, calibration table write, flip,
  colour effect, the four picture levels (customer mid-node scaling and the contrast
  curve), AE strategy, exposure, max gain.

Each arm does what the stock tuning code does for the same control id: a firmware
command through `apical_command`, a value kept in the tuning object, an ISP register
block, or nothing where the stock handler is a no-op (scene mode returns before it
changes anything; the value is kept here so the getter reads it back, as in the open
T31 driver). Pure arithmetic and id maps live in `tx_isp_t30_tuning_math.h` (host test
`tests/t30_tuning_ctl_host_test.c`, guard `tests/check_t30_tuning_ctl.sh`).

Three lifted-code faults were found on the way: `set_sensor_fps` read the sensor fps
callback as a byte (jump to address 0 on the first fps change), its fps id table was
`5,10,15,20,25,30` instead of the stock `5,15,25,30,50,60`, and `apical_command` had no
type 6 (the exposure/gain log2 readout of `GetEVAttr`).

A fourth one (2026-11-07, Lu-Fi/openimp#202): the AWB scene presets (`SetWB` modes 2..8 =
AWB mode ids 0x34..0x3a) all read row 0 of calibration table 255 (`awb_scene_presets`), so
every preset gave neutral gains 128/128. The lifted `get_awb_idx` had its range test
inverted and `awb_mode` stepped four u16 per row. `tx_isp_t30_awb_preset.h` now does what
the SDK-built ko does (get_awb_idx 0x21a08: modes 53..58 -> `awb_idx_table` {1..6} at
.rodata 0xdec, else 0; awb_mode 0x21a30: two u16 per row, `>> 1` into stab 0x31/0x32):
cloudy 146/101, incandescent 73/230, shade 156/93 with the default table. Oracle:
`tools/ko_emu/diff_t30_awb_mode.py` (Unicorn on the vendor ko) -> `tests/t30_awb_mode_oracle.h`;
host test `tests/t30_awb_preset_host_test.c`, guard `tests/check_t30_awb_preset.sh`
(4 mutations incl. the old lift). One addition: a preset row past `_GET_ROWS(255)` (a short
bin table) returns 2 instead of reading past the table; no effect on the 7-row table.

fd close (2026-11-07, #2): `ispcore_slake_module` is plain C after the SDK-built ko 0xe688 (the lift ran only for an
error pointer and called the child slake with NULL), so closing /dev/tx-isp after a killed process stops the core and
releases the sensor i2c client as on the vendor stack; the vic/csi child slakes got their clock array / stream-off
argument fixed. Oracle: `tools/ko_emu/diff_t30_core_slake.py` (`tests/t30_core_slake_oracle.sh`).

Temper (2026-11-07, #202): the 0x8000083 arm also writes the SDK system-table items (manual flag 11,
target 46, max/min 47/48, `tx_isp_t30_temper.h`) and has a get arm; the 0x8000084 arm sets the Temper
frame buffer. OpenIMP T30 enables Temper AUTO at EnableTuning as the vendor libimp does (stock 0x2c0 = 0x83).

Deliberate differences from the vendor `s_ctrl` / `g_ctrl` (openimp #1446, user OK 2026-12-14,
`docs/BEYOND_VENDOR.md`; the remaining per-id gaps stay open there):

- a bad user pointer in an attribute control returns `-EFAULT`; the vendor returns 0 and ignores the copy failure;
- `V4L2_CID_POWER_LINE_FREQUENCY` (anti-flicker) with a value >= 3 returns `-EINVAL`; the vendor returns 0;
- `EXPR_ATTR` set with `unit != 1` in auto mode sends `e.time` as the integration time; the vendor sends 0.

Vendor arms added or made vendor-equal 2026-12-22 (openimp #1446, oracle `tests/t30_ctrl_s.spec` /
`t30_ctrl_g.spec`, `tx_isp_t30_ctrl_set_arms` in `tx_isp_t30_ctrl_blocks.h`): WB preset 0x9a0914 and manual
WB gains 0x8000002 (OEM `apical_isp_wb_s_control`), 2DNS 0x8000081, WDR 0x8000166 / 0x8000169, temper mode
0x8000167, the 0x80000e2 flip pair, anti-flicker through `antiflicker_mode` (values 0..2), ISP process
0x8000164 (only value 1 runs the ISP, OEM register order and messages), temper attr set / get on the tuning
block at + 0xecc, temper buffer 0x8000084 (four 0xa00 steps, the user address is no longer kept and freed at
release: the OEM never stores it), DRC get register order. Sensor events of the flip controls go through the
core subdev's sensor ops like the OEM (-ENODEV / -ENOIOCTLCMD), CONTROL_FPS 0x80000e0 through the core module's
notify.

## Validation boundary

This remains recovery-grade code, but it is no longer static-only. The August
25, 2026 Wyze Video Doorbell v1 T30X/SC4236 cycles proved:

- the recovered module and matching SC4236 sensor module bind on the real
  Linux 3.10.14 target;
- the ISP firmware IRQ/statistics path runs and the processed 1920x1080 path
  has produced recognizable open-driver frames;
- sensor timing/gain calibration now reaches the open simple 3A path;
- the compressed 256-bin histogram decoder, tuning-derived target correction,
  balanced integration/gain partition, and requested anti-flicker mode are
  active in the live branch;
- stock/open exposure traces exposed a real policy difference: stock held
  approximately 1/50-second integration and added gain, while an open
  checkpoint used longer integration and less gain for similar still-frame
  brightness.

The last item is not closed by a good-looking still. Visible flicker remains a
current live defect, and later experimental cycles also include failed
bring-up candidates. The durable validation claim is therefore device bind,
statistics/IRQ execution, processed output, and active AE allocation—not OEM
motion/flicker parity or production stability. Controlled 50/60 Hz tests must
verify integration/gain traces and banding before that claim is upgraded.

The recovery build of that time was deliberately unoptimized and had substantial
text expansion (the default build is now `-Os`, about the size of the vendor module,
see `docs/SIZE.md`). Future refactoring should continue replacing raw-layout accesses
with reviewed types and coherent SDK-backed subsystems.

## V4L2 adapter (`tx_isp_t30_v4l2.c`): experimental, not in the shipped images

`Kbuild` builds the `/dev/videoN` adapter only with `CONFIG_VIDEO_V4L2=y` and `CONFIG_DMA_SHARED_BUFFER=y`; the shipped
3.10.14 T30 kernels set neither, so no released image contains it (openimp #2076). Do not use it next to a streamer: it
opens frame channel 0 and switches the whole ISP graph, and its close stops sensor, VIC and core for the private nodes
too. Known gaps: no owner state shared with `/dev/framechanN`, no `.mmap`, DQBUF waits under the video lock, `O_NONBLOCK`
is not passed on. These need fixing before a kernel config enables the unit.
