# Files of a driver

One file per theme, the same names on every chip: `driver/<soc>/tx_isp_<soc>_<theme>.c`. Done so far: the Apical firmware of T10 / T20.
Each file is a compile unit of its own. T10 builds the T20 files through one-line files in `driver/t10`.

| Theme | Contents |
|---|---|
| module | start of the ISP and of the firmware |
| irq | interrupt routines, event queue, state machine dispatch, threads, flash |
| input | sensor state machine, sensor bus |
| chan | frame channels: crop, scaler, output modes, flip, image stabilisation (T20 DIS) |
| tunctl | tuning commands of the library |
| iqbin | IQ tables and tuning values (T20: `stab`) |
| ae, awb, af | exposure with flicker, white balance, focus values, each with its statistics |
| color, tone | colour matrix, saturation, YUV matrix; gamma, Iridix, contrast, anti fog |
| noise, sharp, raw | noise reduction; sharpening; defect pixels, black level |
| lsc, wdr | lens shading; WDR modes and stitching |
| bridge | kernel 7.x only: the V4L2 sensor driver of the kernel behind the sensor interface of the ISP |
| debug | self test, test pattern |
| osdep, util | register, memory and bus access; fixed point, logarithm, interpolation |

The parts of T10 / T20 that come from the SDK are still in `driver/t20/sdk/source` under the names of the SDK.

Rules:

- `tx_isp_<soc>_int.h` holds only what more than one theme uses: types, macros, prototypes, `extern` variables. No variables, no
  functions except small `static inline` ones.
- A variable used by one theme is `static` there. A shared one is defined in one theme, and `int.h` names that theme.
- Functions keep their names: they are the key to the stock binary and to the tests.
- Tests name a function, not its file: `tests/t20_fw/onefile.sh` prints the path of one text with all units of the T20 firmware,
  `tests/t20_fw/fw_all.c` builds them as one unit. A new unit goes into `fw_all.c` and into `TX_ISP_T20_FW` of both Kbuild files.

The cut is made by a script, not by hand:

    python3 tools/driver_split/split_units.py driver t20 <one big file> tools/driver_split/t20_firmware.tsv --desc tools/driver_split/t20_desc.tsv

`t20_firmware.tsv` is the list of moves (theme, function). Variables, types and macros follow the functions that use them.
Proof of a cut: both trees built without inlining, each function compared word by word after the relocations are resolved.
