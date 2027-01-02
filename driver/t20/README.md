# T20 ISP driver (tx-isp-t20.ko, also built for the T10)

Open source of the Ingenic T20 ISP module: the Apical firmware and the ISP core of the SDK, read from the stock `tx-isp-t20.ko`, and the
Linux side. `driver/t10` builds the same files through one-line files. Layout rules for all chips: `docs/DRIVER_LAYOUT.md`.
How the source was recovered: `docs/T20_RECOVERY_HISTORY.md`.

## Folders

| Folder | Contents |
|---|---|
| `algo/` | the image calculation of the Apical firmware, one file per theme (`ae.c`, `awb.c`, `tone.c`, ...), `fw.c` (the compile unit), `int.h` |
| `core/` | the ISP core and the Linux side: `ae.c`, `irq.c` ... (ISP core themes), `core.c` (unit), `module_dev.c`, `irq_line.c`, `int.h` |
| `input/` | sensor, MIPI receiver (`csi.c`), `vic.c`, `bridge.c` (kernel 7.x), `sensor_ctrl.c`, `sinfo.c` |
| `chan/` | frame channel node (`node.c`) and buffers (`video.c`); the calculation of the channels is `algo/chan.c` |
| `sdk/` | the parts taken over from the SDK; `sdk/source/` has the repaired SDK sources |
| `audit/` | binary audit of the module (`binary_audit.*`) |
| main folder | `Kbuild`, this file, `osdep.h` (kernel names), `units.h` (calls between the units) |

The themes of a group are built as one compile unit (`algo/fw.c`, `core/core.c`); `make ... TX_ISP_ONE_UNIT=n` builds one object per
theme. Object names carry the folder (`algo/ae.o`, `core/ae.o`). Boundaries between the topics and the kernel-version rules:
`docs/DRIVER_LAYOUT.md`.

## Build

3.10.14 against a Thingino T20 kernel output:

```sh
ROOT=/path/to/thingino/output/t20-camera-3.10.14-uclibc
KDIR="$ROOT/build/linux-<revision>"
CROSS="$ROOT/per-package/ingenic-sdk/host/bin/mipsel-linux-"
make -C "$KDIR" M="$(pwd)/driver/t20" ARCH=mips CROSS_COMPILE="$CROSS" modules
```

Result: `driver/t20/tx-isp-t20.ko` (not checked in). Kernel 7.x (7.3.11, 7.4): the same sources with `TX_ISP_T20_K7`; `external/ingenic-sdk/7.x`
must be the SDK tree of the firmware build (the submodule pin has no `7.x/`, openimp #1599), for 7.3 with the `set_fmt` fix of
`v4l2-shim-core.h` (openimp #2759). The platform glue is `sdk/platform.c`, the V4L2 sensor bridge `input/bridge.c`; the differences
between the kernels are in `osdep.h` and the `osdep` files only.

## Tests

`tests/t20_topics.py` (topic boundaries), `tests/t20_fw/` (host build of the firmware, -O0 against -Os), `tests/check_t20_*.sh`. A new
file goes into the folder of who calls it, and into `Kbuild` and the unit file of its group.
