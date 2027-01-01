#!/bin/sh
# check_t20_mem_write_u16_1536.sh [--mutate] [driver/t20]   (openimp #1536)
# Host guard for T20/T10 mem_write_u16 (vendor tx-isp-t20.ko 0x28e28, tx-isp-t10.ko 0x286a8):
# even address = one halfword store, odd address = two byte stores (sb 0(a0), sb 1(a0));
# nothing else in the buffer changes; the return value is addr & 1.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
D=${1:-../driver/t20}; F=$(t20_fw/onefile.sh "$D")
T=$(mktemp -d); trap 'rm -rf $T' EXIT
run() { f=$1
  awk '/^void \*mem_write_u16\(uint8_t \*addr, int16_t value\)$/{p=1} p{print} p&&/^}/{exit}' "$f" > $T/fn.c
  [ -s $T/fn.c ] || { echo "mem_write_u16 not found"; return 1; }
  cat > $T/t.c <<'EOT'
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "fn.c"
int main(void) {
	static uint8_t buf[64] __attribute__((aligned(16))); uint8_t want[64]; int bad = 0, off;
	for (off = 0; off < 4; off++) {
		memset(buf, 0xaa, sizeof(buf)); memcpy(want, buf, sizeof(buf));
		void *r = mem_write_u16(buf + 16 + off, (int16_t)0x9c35);
		want[16 + off] = 0x35; want[17 + off] = 0x9c;
		if (memcmp(buf, want, sizeof(buf))) { printf("FAIL off %d: buffer differs\n", off); bad = 1; }
		if ((uintptr_t)r != (uintptr_t)(off & 1)) { printf("FAIL off %d: return %p\n", off, r); bad = 1; }
	}
	return bad;
}
EOT
  gcc -w -Wno-int-conversion -I$T -o $T/t $T/t.c 2>$T/err || { head -5 $T/err; return 1; }
  $T/t; }
run "$F" || exit 1
if [ $mut = 1 ]; then
  stale() { cmp -s "$F" "$1" && { echo "mutant pattern stale: $1"; exit 1; }; return 0; }
  sed 's/addr\[0\] = (uint8_t)val;/((void **)addr)[0] = (uint8_t)val;/; s/addr\[1\] = (uint8_t)(val >> 8);/((void **)addr)[1] = (uint8_t)(val >> 8);/' "$F" > $T/m1.c; stale $T/m1.c; run $T/m1.c >/dev/null && { echo "mutant 1 (old lift, word stores) survived"; exit 1; }
  sed 's/addr\[1\] = (uint8_t)(val >> 8);/addr[1] = (uint8_t)val;/' "$F" > $T/m2.c; stale $T/m2.c; run $T/m2.c >/dev/null && { echo "mutant 2 survived"; exit 1; }
  sed 's/\*(uint16_t \*)addr = (uint16_t)val;/addr[0] = (uint8_t)val;/' "$F" > $T/m3.c; stale $T/m3.c; run $T/m3.c >/dev/null && { echo "mutant 3 survived"; exit 1; }
fi
echo "t20_mem_write_u16_1536: ok"
