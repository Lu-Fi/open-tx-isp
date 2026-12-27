#!/bin/sh
# check_t31_isr_cache_2008.sh [--mutate] [driver/t31]   (openimp #2008, #2007, #2012, #2035, #2036)
# Source guard: 1. the core ISR drains channel 0 first and runs the day/night apply, the Bayer write and the first top
# select only for status bit 0 (or while channel 0 does not run), as the stock (0x79cc0) does inside its bit-0 branch;
# 2. QBUF drops the CPU's cache lines of a user buffer before it is submitted (stock __buf_prepare 0x1bdfc);
# 3. private_dma_cache_sync syncs the range on kernel 7; 4. the AE zone lock is initialised at compile time, the clock
# array uses GFP_KERNEL, the tuning node error paths give back both minors and leave no error pointer behind.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t31}; n=check_t31_isr_cache_2008
fail() { echo "$n: FAIL $1"; exit 1; }
fn() { awk -v f="$2" '$0 ~ "^[a-z].*[ *]" f "\\(" && !/;[ \t]*$/ {on=1} on{print} on&&/^}/{exit}' "$1"; }
fn "$d/tx_isp_core.c" ispcore_interrupt_service_routine | awk '
	/ISP_REG_9974\)/ { drain = NR }
	/if \(\(interrupt_status & 1\) \|\| !frame_channels\[0\]\.state\.streaming\) \{/ { gate = NR }
	/tx_isp_daynight_apply\(/ { dn = NR } /mbus_to_bayer_write\(/ { by = NR } /tisp_top_sel\(\);/ { top = NR }
	END { exit !(drain && drain < gate && gate < dn && dn < by && by < top) }' || fail "ISR order / gate"
awk '/case TX_ISP_FRAME_IOCTL_LEGACY_QBUF: \{/{on=1} on&&/slot_state != TX_ISP_FRAME_SLOT_FREE/{s=NR}
	on&&/<= 0x20000000\)/{b=NR} on&&/private_dma_cache_sync\(NULL, phys_to_virt\(dma_buffer.y_dma\),/{c=NR}
	on&&/DMA_FROM_DEVICE\);/{f=NR} on&&/__submit_buffer_to_msca\(/{exit !(s && s<b && b<c && c<f)}' "$d/tx_isp_module.c" ||
	fail "QBUF cache sync"
fn "$d/tx_isp_core.c" private_dma_cache_sync | grep -q 'dma_sync_single_for_device(dev, virt_to_phys(vaddr), size, direction);' ||
	fail "kernel 7 range sync"
grep -q 'spin_lock_init' "$d/tx_isp_ae_zone.c" && fail "AE zone lock initialised at run time"
grep -q '__SPIN_LOCK_UNLOCKED(ae_zone_data.lock)' "$d/tx_isp_ae_zone.c" || fail "AE zone lock"
grep -q 'private_kmalloc(clk_array_size, GFP_KERNEL)' "$d/tx_isp_subdev.c" || fail "clock array GFP"
t=$(fn "$d/tx_isp_tuning.c" tisp_code_create_tuning_node)
echo "$t" | grep -q 'unregister_chrdev_region(tuning_devno, 1)' && fail "tuning node gives back one of two minors"
[ "$(echo "$t" | grep -c 'tuning_class = NULL;')" = 2 ] || fail "tuning_class keeps an error pointer"
[ "$(echo "$t" | grep -c 'IS_ERR_OR_NULL(device_create(')" = 3 ] || fail "device_create result"
if [ $mut = 1 ]; then
	k=0
	while IFS='|' read -r f m; do
		w=$(mktemp -d); cp "$d"/tx_isp_core.c "$d"/tx_isp_module.c "$d"/tx_isp_ae_zone.c "$d"/tx_isp_subdev.c "$d"/tx_isp_tuning.c "$w/"
		sed -i "$m" "$w/$f"; cmp -s "$d/$f" "$w/$f" && { echo "$n: mutation did not apply: $m"; rm -rf "$w"; exit 1; }
		if sh "$0" "$w" >/dev/null 2>&1; then echo "$n: mutant not caught: $m"; rm -rf "$w"; exit 1; fi
		rm -rf "$w"; k=$((k + 1))
	done <<'M'
tx_isp_core.c|s/if ((interrupt_status & 1) || !frame_channels\[0\].state.streaming) {/{/
tx_isp_core.c|s/dma_sync_single_for_device(dev, virt_to_phys/__flush_cache_all(); (void)(dev, virt_to_phys/
tx_isp_module.c|s/private_dma_cache_sync(NULL, phys_to_virt(dma_buffer.y_dma),/(void)(phys_to_virt(dma_buffer.y_dma),/
tx_isp_module.c|s/ <= 0x20000000)/ > 0)/
tx_isp_tuning.c|/tuning_class = NULL;    \/\* destroy tests it/d
tx_isp_subdev.c|s/clk_array_size, GFP_KERNEL/clk_array_size, 0xd0/
M
	echo "$n: $k mutants caught"
fi
echo "$n: OK"
