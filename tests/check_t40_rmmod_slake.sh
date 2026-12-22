#!/bin/sh
# check_t40_rmmod_slake.sh [--mutate] [driver/t40]   (Lu-Fi/openimp #1128 #1103)
# Source guard for the T40 rmmod core slake path and the /proc/jz/isp write handlers, checked against the stock
# tx-isp-t40.ko (md5 e64d88e9):
# 1. #1128 ispcore_slake_module passes {op 0, channel} to ispcore_core_ops_init (OEM 0x7b538 "sw s2,36(sp)",
#    0x7b540 "sw zero,32(sp)"); the lift stored only op, core_ops_init indexed core + (junk + 0x4a) * 4 and oopsed.
# 2. #1128 ispcore_video_s_stream keeps s0 / s4 as byte addresses (OEM 0x7a7e4 "addiu s4,s0,60", 0x7a820 "addiu s4,s4,4",
#    0x7a880 "addiu s4,s4,216" / 0x7a860 "li s6,1296"): as uintptr_t * the walks scaled by 4 and the channel walk
#    never ended (streamoff on heap garbage at rmmod).
# 1b. #1128 the slake clock walk tests the count signed (OEM 0x7b718 "bgez s1"); unsigned it never ended.
# 2b. #1128 the bring-up seeds core +0x3c (module.submods[]) with the sensor subdev (the OEM never does); releasing the
#    sensor must drop it, else the slake walk calls the unloaded sensor's ops.
# 3. #1103 isp-w00 / isp-w01 get the OEM .write (video_input_cmd_fops .data 0xd38 = video_input_cmd_set 0x768c,
#    isp_csi_fops .data 0xe68 = isp_csi_cmd_set 0x9834) and the CSI "reset" walks every channel under the +0x250 lock.
# --mutate: each check must also fail on a one-line mutation of the source.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t40}
f=$d/tx_isp_t40_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t40]" >&2; exit 2; }

body() { # $1 file, $2 function header line (exact): prints the function body
	awk -v h="$2" '$0 == h {p=1} p {print} p && /^}/ {exit}' "$1"
}

run() {
	src=$1; bad=0
	sl=$(body "$src" 'int32_t ispcore_slake_module(uintptr_t a0)')
	echo "$sl" | grep -q 'uint32_t local_20\[2\]' && echo "$sl" | grep -q '^    local_20\[1\] = s2;' &&
		echo "$sl" | grep -q 'ispcore_core_ops_init)(s1, (uintptr_t)local_20);' ||
		{ echo "check_t40_rmmod_slake: #1128 slake does not pass {0, channel} to ispcore_core_ops_init"; bad=1; }
	echo "$sl" | grep -q 'if ((int32_t)s1 >= 0) { goto ispcore_slake_module0x2c8; }' ||
		{ echo "check_t40_rmmod_slake: #1128 slake clock walk is not a signed count"; bad=1; }
	vs=$(body "$src" 'int64_t ispcore_video_s_stream(uintptr_t a0, uintptr_t a1)')
	# #539: readable since 2026-12-22 (oracle_t40_s_stream_539.py): char * byte addresses, 6 x 216-byte channels
	echo "$vs" | grep -q '^    char \*sd = (char \*)a0;' && echo "$vs" | grep -q 'slot = (uint32_t \*)(sd + 60); slot != (uint32_t \*)(sd + 124); slot++' ||
		{ echo "check_t40_rmmod_slake: #1128 ispcore_video_s_stream sd/slot walk is not byte based (sd + 60 .. sd + 124)"; bad=1; }
	echo "$vs" | grep -q 'for (i = 0; i < 6; i++) {' && echo "$vs" | grep -q '(core + 628) + i \* 216;' ||
		{ echo "check_t40_rmmod_slake: #1128 channel walk is not 6 x 216 bytes"; bad=1; }
	rs=$(body "$src" 'static int regtrace_release_sensor_subdev(uintptr_t sd)')
	echo "$rs" | grep -q '(uintptr_t)ispcore_sd + 0x3c + k \* 4) = 0;' ||
		{ echo "check_t40_rmmod_slake: #1128 sensor release does not drop the sensor from the core submods"; bad=1; }
	grep -q 'T40_BSS_ADDR(t40_isp_proc_fops))\[0\]\.write = t40_video_input_cmd_set;' "$src" &&
		grep -q 'T40_BSS_ADDR(t40_isp_proc_fops))\[1\]\.write = t40_isp_csi_cmd_set;' "$src" ||
		{ echo "check_t40_rmmod_slake: #1103 isp-w00/isp-w01 have no OEM write handler"; bad=1; }
	cs=$(body "$src" 'noinline ssize_t t40_isp_csi_cmd_set(struct file *file, const char __user *ubuf, size_t count, loff_t *ppos)')
	echo "$cs" | grep -q 'spin_lock_irqsave((spinlock_t \*)(dev + 0x250), flags);' &&
		echo "$cs" | grep -q '\*(uint32_t \*)(dev + 0x234 + i \* 4) = 3;' && echo "$cs" | grep -q 'csi_phy_start(dev, i);' ||
		{ echo "check_t40_rmmod_slake: #1103 CSI reset differs from the OEM (lock +0x250, state +0x234[i] = 3, phy start)"; bad=1; }
	return $bad
}

run "$f" || exit 1
echo "check_t40_rmmod_slake: ok (#1128 slake channel argument + signed clock walk + video_s_stream byte walks + sensor submod release, #1103 isp-w00/w01 write handlers)"
[ $mut = 1 ] || exit 0
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
n=0
for m in 's/^    local_20\[1\] = s2;/    local_20[1] = 0;/' \
	 's/if ((int32_t)s1 >= 0) { goto ispcore_slake_module0x2c8; }/if (s1 >= 0) { goto ispcore_slake_module0x2c8; }/' \
	 's/slot != (uint32_t \*)(sd + 124); slot++/slot != (uint32_t *)(sd + 496); slot++/' \
	 's/(core + 628) + i \* 216;/(core + 628) + i * 864;/' \
	 's/\[0\]\.write = t40_video_input_cmd_set;/[0].write = NULL;/' \
	 's/\[1\]\.write = t40_isp_csi_cmd_set;/[1].write = NULL;/' \
	 's/(dev + 0x234 + i \* 4) = 3;/(dev + 0x234 + i * 4) = 2;/' \
	 's/(uintptr_t)ispcore_sd + 0x3c + k \* 4) = 0;/(uintptr_t)ispcore_sd + 0x3c + k * 4) = (uint32_t)sd;/'; do
	n=$((n + 1))
	sed "$m" "$f" > "$tmp/m.c"
	cmp -s "$f" "$tmp/m.c" && { echo "check_t40_rmmod_slake: mutation $n did not apply"; exit 1; }
	run "$tmp/m.c" >/dev/null && { echo "check_t40_rmmod_slake: mutation $n not detected"; exit 1; }
done
echo "check_t40_rmmod_slake: $n mutations detected"
