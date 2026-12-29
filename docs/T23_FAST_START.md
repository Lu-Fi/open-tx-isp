# T23 kernel fast start (`fast_start=1`)

User page. The technical description (handler order, adoption rules, parameters) is in
[driver/t23/README.md](../driver/t23/README.md#vendor-frame-path-and-kernel-fast-start-openimp-1173).

## What it does

On a T23 the open ISP module can prepare the first video channel (channel 0) **inside the kernel**, right after the
sensor module has loaded, like the vendor SDK's "Zeratul" fast start: the ISP is started, the channel 0 buffers are
set up and the stream is running before any application has opened a device. The streamer then finds a running
channel and only attaches to it, so the first picture is ready earlier.

- T23 only. Default **off** (`fast_start=0`): nothing changes for anybody who does not set it.
- It uses the vendor frame path (`frame_path=1`, implied), which is the vendor's own frame channel code lifted
  bit-exact; it cannot be combined with `direct_mode=1` (IVDC direct mode).
- Measured on a T23 test camera (sc1a4t, runtime `insmod`, same sequence with and without the parameter): channel 0
  primed 200-250 ms after the module load, first channel 0 frame 330 ms after load (before any application), first
  application snapshot 459-470 ms after the module load against 579-589 ms with `fast_start=0`. Flashed image, cold
  boot (same test camera, `BR2_ISP_PARAMS="fast_start=1"`, stock boot order): the ISP module loads at kernel time
  7.73 s, channel 0 is primed at 8.09 s (260 ms after load) and the first channel 0 frame arrives at 8.19 s (360 ms
  after load), 0 oops. The streamer only starts ~6 s later in the stock init order, so for a real power-on gain the
  ISP/sensor modules and the streamer have to be started early in the boot scripts; the first frame is also dark
  until AE settles (no AE start point yet).

## How to enable

Module parameter (read-only, set at load time):

    insmod tx-isp-t23.ko fast_start=1

In a thingino build add it to the ISP module parameters:

    BR2_ISP_PARAMS="fast_start=1"

The channel size comes from `init_vw` / `init_vh` / `nrvbs` (module parameters, else the vendor bootargs
`init_vw=` `init_vh=` `nrvbs=`, else the sensor size and 2 buffers). It must equal the size of the application's
channel 0 (for example 1280x720 on a 720p sensor); a different size is not adopted and the application falls back
to its own buffers (an error line names the mismatch). The reserved region is freed behind the first channel 0 frame:
the module sets `fs_chn0_paddr` to 0 when the ISP has left it (openimp #2548; older libraries keep it reserved).

Needs an `rmem=` region on the kernel command line, like any T23 setup.

## What you see

Kernel log (`dmesg`):

- `t23: fast_start: ch0 1280x720 x2 primed at 0x... (NCU 0x...+0x...), N ms after load`: the kernel prepared channel 0
  (size, buffer count, physical address, time since module load).
- `t23: fast_start: first ch0 frame N ms after load`: the first frame arrived, before any application.
- `t23: fast_start: no sensor after 10 s, not primed` / `no rmem= on the cmdline` / `no frame channel 0` /
  `... failed (-N)`: the prime did not run; the module then behaves as with `fast_start=0`.
- `t23: fast_start: NCU 0x... + ch0 WxH xN end at 0x..., past rmem end 0x..., not primed` / `ch0 WxH xN out of
  range, not primed`: the requested channel 0 does not fit into `rmem=` (or width/height are outside 1..4096,
  `nrvbs` outside 1..8); nothing is written into memory, the module behaves as with `fast_start=0`.
- `t23: fast_start: prime failed (-N), kernel session closed`: a step failed after the ISP was opened; the kernel
  closed its session again, so the streamer starts on a clean ISP.
- `t23: fast_start: /dev/tx-isp already in use, not primed`: an application opened the ISP first (it waited 12 s
  and gave up); the prime is skipped.
- `t23: fast_start: sensor going, kernel channel 0 stopped`: the sensor module was removed while only the kernel
  prime was running.
- `t23: fast_start: links destroyed while the kernel channel 0 streams, kernel channel 0 stopped`: an application
  session that never used channel 0 (no FrameSource, e.g. only Open / AddSensor / EnableSensor / DisableSensor) ran
  `IMP_ISP_DisableSensor` on the primed ISP. The kernel channel is stopped and the kernel session closed first, so the
  call returns 0, the sensor stops and the next streamer starts on an un-primed ISP (openimp #1206).
- `Streaming off, will not wait for buffers,chan index 0`, when a streamer stops or restarts a channel: a frame dequeue
  was waiting (or arrived) when the stream went off and returns `-EINVAL`. Not a fault. The vendor prints it with
  `isp_printf(2, ...)` (`frame_channel_unlocked_ioctl`, tx-isp-t23.ko 0xf778), and `isp_printf` calls `dump_stack()` for
  every level >= 2, so there a `Call Trace` follows. Ours prints the line at level 1, without the dump (openimp #1205,
  #2518).

OpenIMP (application log):

- `[VBM] CreatePool: chn=0 adopts the kernel fast-start buffers 0x...`: the library took over the buffers the kernel
  primed as its channel 0 pool (the vendor `RVBMPool0`). If it does not appear, the sizes do not match or fast start is
  off.

## Limits

- Needs a matching OpenIMP `next` (older libraries do not know the module's `fs_chn0_paddr` / `fs_ncu_size` and would
  allocate over the primed frames).
- The vendor probes the sensor synchronously inside its own probe. The sensor here is a separate module, so the
  prime runs in a **kernel thread** that waits (up to 10 s) for the sensor, and the first open of `/dev/tx-isp`
  **waits for the prime to finish**. A streamer started right after the sensor module therefore blocks a few hundred
  ms in its first open; that is intended.
- The `init_vw` bootarg variant (size from the kernel command line instead of the module parameters) follows the vendor
  code path but is untested on a device.
- Three deliberate error-path fixes in the vendor frame path differ from the vendor binary (non-NV12 queue request
  releases its lock, a failed probe of `framechan0` does not unwind index -1, the interrupt event record is
  zero-initialised) plus a module owner on the channel file ops; listed in OpenIMP
  [docs/OPENIMP_BEYOND_VENDOR.md](https://github.com/Lu-Fi/openimp/blob/next/docs/OPENIMP_BEYOND_VENDOR.md) section 6.28.
- After the last user session closes the kernel session is closed too and `fs_chn0_paddr` / `fs_ncu_size` read 0,
  so a later streamer uses its own buffers; the modules unload as before.
- Without any streamer, `rmmod sensor_...` works too: the kernel prime holds no sensor module reference; the sensor
  removal stops channel 0 and closes the kernel session first (openimp #1199).
- A stop and start of the sensor inside one application session (for example a mode change) works like the
  vendor: only the first tx-isp stream-on after a prime that really started the stream is skipped.

## Related parameter: `frame_path`

`frame_path=1` (read-only, default 0) runs the lifted vendor frame channel code without the kernel prime. Used by
`fast_start`; usable alone for comparison with the vendor module.
