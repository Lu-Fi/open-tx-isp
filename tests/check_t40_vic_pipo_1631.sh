#!/bin/sh
# openimp #1631 guard: tx_isp_subdev_pipo (VIC ioctl 0x3000009) writes the VIC object like stock tx-isp-t40.ko
# (md5 see SOURCES.txt, tx_isp_subdev_pipo 0x61dc..0x63c4): list heads / free list / lock at +1960 + ch*36,
# buffer entries at +840 + (ch*5+i)*32 (slot word +16), all byte offsets (no sizeof(uintptr_t) scaling),
# arg +0 = 0 (stock: ispvic_frame_channel_qbuf, not ported, openimp #1883), +8 clearbuf, +12 s_stream, +16 sd, bank registers in the VIC window.
# The function text is compiled on the host in a low (32-bit) mapping and compared byte for byte with a model
# written from the stock disassembly, over channel 0..4 x bank 0/1 x bank_value x index 0..2.
# --mutate: source mutants must fail.
set -e
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-driver/t40}; f=$d/tx_isp_t40_recovered.c
[ -r "$f" ] || { echo "usage: $0 [--mutate] [driver/t40]"; exit 2; }
CC=${HOSTCC:-cc}
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT

run() {
	python3 - "$1" "$w/fn.c" <<'EOF' || return 1
import re, sys
src = open(sys.argv[1]).read()
def grab(sig, end='\n}\n'):
    i = src.index(sig); j = src.index(end, i); return src[i:j + len(end)]
arg = grab('struct t40_vic_pipo_arg {', '\n};\n').replace('void *', 'uint32_t ')  # MIPS32 layout on the host
out = arg + grab('struct t40_vic_pipo_sd {', '\n};\n') + grab('int64_t tx_isp_subdev_pipo(uintptr_t sd_addr, uintptr_t arg_addr)\n{')
open(sys.argv[2], 'w').write(out)
EOF
	cat > "$w/h.c" <<'EOF'
#define _GNU_SOURCE
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
static uint32_t cal_ret, lock_ptr;
static int64_t tx_isp_vic_index_cal(uintptr_t *vic, uint32_t idx) { (void)vic; (void)idx; return cal_ret; }
static int32_t private_spin_lock_init(int32_t *l) { lock_ptr = (uint32_t)(uintptr_t)l; return 0; }
int ispvic_frame_channel_clearbuf(void) { return 2; }
int ispvic_frame_channel_s_stream(void) { return 3; }
#include "fn.c"
#define LOW 0x20000000UL
#define SZ 0x80000UL
enum { SD = 0, VIC = 0x1000, ARG = 0x20000, REG = 0x30000 };
#define W(b, o) (*(uint32_t *)((b) + (o)))
/* stock tx_isp_subdev_pipo 0x61dc..0x63c4, written from the disassembly */
static void model(uint8_t *m, uint32_t index)
{
    uint32_t vic = (uint32_t)(uintptr_t)(m + VIC), a = (uint32_t)(uintptr_t)(m + ARG), i, a1, sh, *p;
    uint8_t *v = m + VIC, *ar = m + ARG, *reg = m + REG;
    uint32_t ch = W(ar, 36), c = ch * 36, s4 = vic + c + 1972;
    W(v, (ch + 202) * 4 + 4) = a;                                    /* 0x6240..0x6258 */
    W(v, c + 1964) = W(v, c + 1968) = vic + c + 1964;                /* 0x6260..0x6274 */
    W(v, c + 1980) = W(v, c + 1984) = vic + c + 1980;                /* 0x627c..0x6298 */
    W(v, c + 1972) = W(v, c + 1976) = s4;                            /* 0x6278..0x62a8 */
    lock_ptr = vic + c + 1960;                                       /* 0x6280, 0x628c: spin_lock_init */
    W(ar, 0) = 0;                                                   /* 0x62ac..0x62b4: stock qbuf, ours 0 (#1883) */
    W(ar, 8) = (uint32_t)(uintptr_t)ispvic_frame_channel_clearbuf;  /* 0x62b8..0x62c0 */
    W(ar, 12) = (uint32_t)(uintptr_t)ispvic_frame_channel_s_stream; /* 0x62c4..0x62d0 */
    W(ar, 16) = (uint32_t)(uintptr_t)(m + SD);                      /* 0x62d4 */
    a1 = (index << 16) + 832;
    for (i = 0; i < 5; i++) {                                        /* 0x62e4..0x6348 */
        uint32_t n = (W(ar, 36) * 5 + i) << 5, e = vic + n + 840, prev = W(v, c + 1976);
        W(v, n + 856) = i;
        W(v, c + 1976) = e;
        W(v, n + 840) = s4;
        W(v, n + 844) = prev;
        *(uint32_t *)(uintptr_t)prev = e;
        if (W(ar, 32)) { W(reg, a1) = 0; W(reg, a1 + 20) = 0; }
        else { W(reg, a1 - 40) = 0; W(reg, a1 - 20) = 0; }
        a1 += 4;
    }
    p = (uint32_t *)(reg + (index << 16) + 428);                     /* 0x6350..0x6384 */
    sh = W(ar, 32) << 2;
    *p = (*p & ~(15u << sh)) | (W(ar, 28) << sh);
}
int main(void)
{
    uint8_t *m = mmap((void *)LOW, SZ, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    static uint8_t ref[SZ], live[SZ];
    uint32_t ch, bank, bv, idx, ref_lock;
    int bad = 0;
    if (m != (void *)LOW) { printf("no low mapping\n"); return 1; }
    for (ch = 0; ch < 5; ch++) for (bank = 0; bank < 2; bank++) for (bv = 0; bv < 16; bv += 5) for (idx = 0; idx < 3; idx++) {
        struct t40_vic_pipo_arg *arg = (void *)(m + ARG);
        int64_t r;
        memset(m, 0xa5, SZ);
        ((struct t40_vic_pipo_sd *)(m + SD))->vic = (uintptr_t *)(m + VIC);
        W(m + VIC, 232) = (uint32_t)(uintptr_t)(m + REG);
        arg->channel = ch; arg->bank = bank; arg->bank_value = bv; arg->index = 7;
        cal_ret = idx;
        memcpy(live, m, SZ);            /* the model needs the live addresses: run it in place, keep the */
        model(m, idx); ref_lock = lock_ptr;   /* result, restore the input */
        memcpy(ref, m, SZ);
        memcpy(m, live, SZ);
        lock_ptr = 0;
        r = tx_isp_subdev_pipo((uintptr_t)(m + SD), (uintptr_t)(m + ARG));
        if (r != 0 || lock_ptr != ref_lock || memcmp(ref, m, SZ)) {
            size_t k = 0;
            while (k < SZ && ref[k] == m[k]) k++;
            if (bad++ < 5) printf("case ch=%u bank=%u bv=%u idx=%u: r=%lld lock %x/%x first diff +0x%zx\n",
                                  ch, bank, bv, idx, (long long)r, lock_ptr, ref_lock, k);
        }
    }
    if (tx_isp_subdev_pipo((uintptr_t)(m + SD), 0) != -22) bad++;
    printf("%s\n", bad ? "FAIL" : "ok");
    return bad != 0;
}
EOF
	$CC -O1 -w -fno-pie -no-pie -I"$w" -o "$w/h" "$w/h.c" && "$w/h" | tail -1 | grep -qx ok
}
run "$f" || { echo "FAIL: tx_isp_subdev_pipo does not write the VIC object like stock"; exit 1; }
if [ $mut = 1 ]; then
	t=$w/m.c; n=0; k=0
	for s in 's/tmp_a1 = (uintptr_t)vic + tmp_a1;/tmp_a1 = (uintptr_t)(vic + tmp_a1);/' \
		's/tmp_a0 = (uintptr_t)vic + (uintptr_t)tmp1;/tmp_a0 = (uintptr_t)(vic + tmp1);/' \
		's/tmp_a0 = (uintptr_t)vic + tmp_a0;/tmp_a0 = (uintptr_t)(vic + tmp_a0);/' \
		's/\*(uint32_t \*)((char \*)arg + 0) = (uint32_t)tmp1;/*(uint32_t *)((char *)arg + 0) = 1;/' \
		's/tmp1 = tmp_a1 + 20;/tmp1 = tmp_a1 + 16;/'; do
		n=$((n + 1)); sed "$s" "$f" > "$t"
		if cmp -s "$f" "$t"; then echo "mutant $n did not apply: $s"; exit 1; fi
		run "$t" 2>/dev/null && { echo "mutant $n survived: $s"; exit 1; }
		k=$((k + 1))
	done
	echo "mutants: $k/$n killed"
fi
echo "check_t40_vic_pipo_1631: ok"
