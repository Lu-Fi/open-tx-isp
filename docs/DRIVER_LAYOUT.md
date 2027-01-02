# Files of a driver

One file per theme, the same names on every chip: `driver/<soc>/tx_isp_<soc>_<theme>.c`. Done so far: the Apical firmware of T10 / T20 and the ISP
core of their SDK. The themes of a group are built together as one compile unit: `tx_isp_t20_fw.c` (firmware) and `tx_isp_t20_core.c`
(ISP core). T10 builds the same two files through one-line files in `driver/t10`.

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

The ISP core that comes from the SDK (before: `tx-isp-core.c`, `tx-isp-core-tuning.c`) has the same themes, with `core` in the name:
`tx_isp_t20_core_<theme>.c` and `tx_isp_t20_core_int.h`. It has types and headers of its own, so it does not share files with the
firmware.

One unit per group, not one per theme, because of the size (T20, 3.10, code of the module):

| Build | Code | Against the big files |
|---|---|---|
| big files (before) | 251977 | |
| one unit per theme | 265109 | +5.2 % |
| one unit per group | 252213 | +0.1 % |

- A function that was `static` in the big file and is called from another theme is written with `T20_FW_FN` or `T20_CORE_FN`. In the one
  unit this means `static`, so the compiler merges small functions as before.
- `make ... TX_ISP_ONE_UNIT=n` (T20 only) builds one unit per theme: proof that every theme declares what it uses.

The smaller parts of the SDK are units of their own, named `<theme>_<part>`:

| File | Was | Contents |
|---|---|---|
| `tx_isp_t20_module_dev.c` | `tx-isp-device.c` | module start and end, probe, pipeline |
| `tx_isp_t20_irq_line.c` | `tx-isp-interrupt.c` | the interrupt line, enable mask, dispatch to the blocks |
| `tx_isp_t20_input_sensor.c` | `tx-isp-video-in.c` | sensor registration and selection |
| `tx_isp_t20_input_csi.c` | `tx-isp-csi.c` | MIPI receiver |
| `tx_isp_t20_input_vic.c` | `tx-isp-vic.c` | VIC |
| `tx_isp_t20_chan_node.c`, `.h` | `tx-isp-frame-channel.*` | channel nodes: ioctls, buffer queue |

`driver/t20/sdk` keeps the one-line files that take a source of the SDK, small headers and the platform glue of 7.x. The headers of the SDK
(`tx-isp-csi.h` ...) keep their names, they come from the SDK.

## Kernel versions (T10 / T20)

The driver builds for 3.10.14, 7.3.11 and 7.4. Only Kbuild and these files may ask which kernel it is:

| File | Contents |
|---|---|
| `tx_isp_t20_osdep.h` | names, macros and constants: clocks, proc files, file handles, subdevice controls |
| `tx_isp_t20_osdep_video.c`, `.h` | channel nodes: buffer layout, time stamp, the entries of the vb2 and ioctl tables, file handle; the vb2 memory functions and the MMAP pool |
| `tx_isp_t20_osdep_dev.h` | media device, stream state of the subdevices, remove(), platform glue of 7.x |
| `tx_isp_t20_osdep_file.h` | reading the tuning file |

- A unit that needs something from the kernel in two forms uses a name from `tx_isp_t20_osdep.h`.
- The sensor bridge (`tx_isp_t20_bridge.h`) has the same functions on every kernel. On 3.10 they say "no bridge".
- One real difference stays in the channel file: who waits for a frame, under which lock, and who wakes him. The question there is
  `if (OSDEP_WAIT_UNLOCKED)`, a constant, so the compiler drops the other way.
- `tests/check_t20_osdep_1958.sh` fails on any other place.

## Boundaries between the topics (T10 / T20)

Every topic of the firmware has a header `tx_isp_t20_<topic>.h` (`osdep`: `tx_isp_t20_osdep_bus.h`) with what the others may use: its
functions, and small functions that read or set a part of its state (`t20_ae_gain_log2()`, `t20_wdr_mode()`, `t20_awb_keep()`).
`tx_isp_t20_int.h` includes them all. Everything else of a topic is private:

- its variables are `static`, also when another topic needs the value: it gets a function;
- its object in the firmware context (`struct t20_fsm_<name>`) is used by this topic only. The context keeps the layout of stock. The
  dispatcher (`irq`, `module`) knows state and interrupt mask (`hdr`) of each object.

`tx_isp_t20_units.h` has the functions one compile unit calls in another (firmware, ISP core, sensor, interrupt line); both sides include it.
No `.c` file declares something from outside itself.

The topics are one compile unit, so the compiler does not see a violation. `tests/t20_topics.py` does; it also has the list of what is
shared on purpose: `stab` (the table of the tuning interface), `__fw` (memory of the firmware), the lock of the top registers and the
trace switches.

Rules:

- `tx_isp_<soc>_int.h` holds only what more than one theme uses: types, macros, prototypes, `extern` variables. No variables, no
  functions except small `static inline` ones.
- A variable used by one theme is `static` there. A shared one is defined in one theme, and `int.h` names that theme.
- Functions keep their names: they are the key to the stock binary and to the tests.
- Tests name a function, not its file: `tests/t20_fw/onefile.sh` prints the path of one text with all units of the T20 firmware,
  `tests/t20_fw/fw_all.c` builds them as one unit. `tests/t20_fw/corefile.sh` does the same for the ISP core. A new theme goes into
  `fw_all.c`, `tx_isp_t20_fw.c` (or `tx_isp_t20_core.c`) and the lists in `driver/t20/Kbuild`.

The cut is made by a script, not by hand:

    python3 tools/driver_split/split_units.py driver t20 <one big file> tools/driver_split/t20_firmware.tsv --desc tools/driver_split/t20_desc.tsv

`t20_firmware.tsv` is the list of moves (theme, function). Variables, types and macros follow the functions that use them.
Proof of a cut: both trees built without inlining, each function compared word by word after the relocations are resolved.

The ISP core uses `t20_core.tsv` and `t20_core_desc.tsv` in the same directory.
