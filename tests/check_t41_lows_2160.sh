#!/bin/sh
# check_t41_lows_2160.sh [--mutate]   (openimp #2160)
# T41 debug nodes and IVDC line buffer: command text ends at `count`, arguments are not read behind it; REQBUFS checks
# direct_mode before it takes the buffer and frees the buffer of an earlier REQBUFS; the RAW inject tool has a lock and
# removes its proc entries first; the heap census reads no registers while the input is stopped.
# Source guard, host run of t41w_cmd_end; behaviour: oracle_t41_ivdc_pad_event.py, oracle_t41_vic_cmd_set_539aa.py.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
body() { awk -v h="$2" '!p&&index($0,h)&&/^[a-z]/&&!/;$/&&!/;.*\/\*/{p=1} p{print} p&&/^}/{exit}' "$1"; }
flat() { body "$1" "$2" | tr -d '\n\t'; }
no() { echo "check_t41_lows_2160: $1"; return 1; }
all() {
	r=$1/tx_isp_t41_recovered.c j=$1/tx_isp_t41_rawinject.c h=$1/tx_isp_t41_heapwatch.c
	{ echo '#include <string.h>'; body "$r" ' t41w_cmd_end('; cat <<'C'
int main(void)
{
	static char b[80]; int n, i;
	for (n = 0; n < 33; n++) {
		memset(b, '7', 80); t41w_cmd_end(b, n, 1);
		for (i = 0; i < 80; i++) if (b[i] != (i >= n && i < 33 ? 0 : '7')) return 1;
	}
	memset(b, '7', 80); t41w_cmd_end(b, 40, 0);
	for (i = 0; i < 80; i++) if (b[i] != (i == 40 ? 0 : '7')) return 2;
	return 0;
}
C
	} > "$T/h.c"
	gcc -w -o "$T/h" "$T/h.c" 2>/dev/null && "$T/h" || { no "the command text is not ended at count"; return 1; }
	for f in t41_isp_vic_cmd_set t41_proc_ivdc_writel; do
		flat "$r" " $f(" | grep -q 'copy_from_user(buf, ubuf, count)) {[^}]*}t41w_cmd_end(buf, count, small);' || { no "$f: text not ended"; return 1; }
	done
	flat "$r" ' t41_isp_vic_cmd_set(' | grep -q 'end + 1' && { no "snapraw: second argument read behind the text"; return 1; }
	x=$(flat "$r" ' t41_video_input_cmd_set(')
	echo "$x" | grep -q 'end + 1\|sen) + 1' && { no "isp-w01: argument read behind the text"; return 1; }
	[ "$(echo "$x" | grep -o 'p += \*p != 0' | wc -l)" = 2 ] || { no "isp-w01: one separator is skipped only when it is there"; return 1; }
	x=$(flat "$r" ' ivdc_pad_event_handle(')
	echo "$x" | grep -q '(uint32_t)direct_mode - 1 > 3) {.*return -EINVAL;.*private_dma_free_coherent(sd->dev, ivdc->buf_size, ivdc->buf_vaddr, ivdc->buf_paddr);.*T41_IVDC_ALLOC_LINEBUF.*dma_alloc_coherent' || { no "REQBUFS: mode test and free before the allocation"; return 1; }
	grep -q '^void isp_module_frame_done_wakeup(int32_t event_arg)	' "$r" || { no "isp_module_frame_done_wakeup is void in stock (0xc968)"; return 1; }
	for f in rj_ctl_write rj_buf_write rj_buf_read; do
		flat "$j" " $f(" | grep -q 'mutex_lock_interruptible(&rj_lock)).*mutex_unlock(&rj_lock);' || { no "$f without the lock"; return 1; }
	done
	flat "$j" ' t41_rawinject_exit(' | grep -q 'remove_proc_entry("t41_rawbuf", NULL);.*rj_free();' || { no "rawinject exit: entries first"; return 1; }
	flat "$h" ' t41_hw_census_get(' | grep -q 'if (!t41_isp_regs_live()).*return.*t41_hw_dma_census' || { no "census with the clocks off"; return 1; }
	grep -q 'module_param_cb(t41_heap_census, &t41_hw_census_ops, NULL, 0400);' "$h" || { no "census readable for everyone"; return 1; }
	[ "$(grep -c 'if (t41_hw_read_port(r))' "$h")" = 2 ] && flat "$h" ' t41_hw_read_port(' | grep -q '0x501c8.*0x501d8.*0x50208.*0x50218' || { no "census reads the LCE RAM ports"; return 1; }
}
all "$D" || exit 1
if [ $mut = 1 ]; then
	k=0
	while IFS='|' read -r file e; do
		rm -rf "$T/m"; mkdir "$T/m"; cp "$D"/tx_isp_t41_recovered.c "$D"/tx_isp_t41_rawinject.c "$D"/tx_isp_t41_heapwatch.c "$T/m/"
		sed -i "$e" "$T/m/$file"; cmp -s "$D/$file" "$T/m/$file" && { no "mutant did not apply: $e"; exit 1; }
		all "$T/m" > /dev/null 2>&1 && { no "mutant survived: $e"; exit 1; }
		k=$((k + 1))
	done <<'M'
tx_isp_t41_recovered.c|s/small ? 33 - count : 1/1/
tx_isp_t41_recovered.c|s/end + (\*end != 0), NULL, 0);$/end + 1, NULL, 0);/
tx_isp_t41_recovered.c|s/(uint32_t)direct_mode - 1 > 3) {/(uint32_t)direct_mode - 1 > 4) {/
tx_isp_t41_recovered.c|/^            private_dma_free_coherent(sd->dev, ivdc->buf_size, ivdc->buf_vaddr, ivdc->buf_paddr);$/d
tx_isp_t41_rawinject.c|0,/mutex_unlock(&rj_lock);/s/mutex_unlock(&rj_lock);//
tx_isp_t41_heapwatch.c|s/if (!t41_isp_regs_live())/if (0)/
tx_isp_t41_heapwatch.c|s/ r == 0x50218;/ 0;/
M
	echo "check_t41_lows_2160: $k/7 mutants killed"
fi
echo "check_t41_lows_2160: ok"
