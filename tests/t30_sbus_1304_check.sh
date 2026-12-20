#!/bin/sh
# openimp #1304: the T30 isp/i2c bus sample callbacks are real functions (vendor tx-isp-t30.ko isp_io_*/i2c_io_*).
# Cuts them out of the lifted unit, runs them against a register/I2C mock and checks the stored callbacks.
set -e
cd "$(dirname "$0")"
SRC=../driver/t30/tx_isp_t30_recovered.c
T=$(mktemp -d); trap 'rm -rf $T' EXIT
a=$(grep -n '^ \* ISP-register bus sample callbacks' $SRC | cut -d: -f1); a=$((a-1))
b=$(grep -n '^ \* The SPI and IRQ helpers are unprototyped' $SRC | cut -d: -f1); b=$((b-2))
[ "$a" -gt 0 ] && [ "$b" -gt "$a" ] || { echo "FAIL: markers not found"; exit 1; }
sed -n "${a},${b}p" $SRC > $T/fn.inc
cat > $T/t.c <<'EOC'
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
struct t20_sbus_lock { uint32_t field_0, irq_masked; };
struct t20_sbus { uint32_t mask; uint8_t device; uint32_t control; void *p_control;
	uint32_t (*read_sample)(struct t20_sbus *, uint32_t, uint8_t);
	void (*write_sample)(struct t20_sbus *, uint32_t, uint32_t, uint8_t); };
static uint32_t reg[16]; static int irq_dis, irq_en; static uint8_t last[16]; static unsigned last_n; static uint8_t last_dev;
int printk(const char *f, ...) { (void)f; return 0; }
int32_t system_hw_interrupts_disable(void) { irq_dis++; return 0; }
int32_t system_hw_interrupts_enable(void) { irq_en++; return 0; }
int32_t APICAL_READ_32(int32_t a) { return reg[a / 4]; }
uint32_t APICAL_READ_8(uint32_t a) { return (reg[a / 4] >> ((a & 3) * 8)) & 0xff; }
/* APICAL_READ_16 is the real one from the cut (openimp #1601: a mock here hid its missing body) */
static unsigned char apical_ext_sytem_mem[248];
uint16_t system_isp_read_16(uint32_t a) { return (reg[a / 4] >> ((a & 2) * 8)) & 0xffff; }
int32_t APICAL_WRITE_32(int32_t a, uint32_t v) { reg[a / 4] = v; return 0; }
#include "fn.inc"
int main(void)
{
	struct t20_sbus b; struct t20_sbus_lock lk = {0, 0};
	memset(&b, 0, sizeof b);
	apical_sbus_isp_init(&b);
	assert(b.read_sample == (void *)isp_io_read_sample && b.write_sample == (void *)isp_io_write_sample);
	apical_sbus_i2c_init(&b);
	assert(b.read_sample == (void *)i2c_io_read_sample && b.write_sample == (void *)i2c_io_write_sample);
	reg[1] = 0x11223344;
	isp_io_write_sample(&b, 4, 0xaa, 1); assert(reg[1] == 0x112233aa);
	isp_io_write_sample(&b, 6, 0xbeef, 2); assert(reg[1] == 0xbeef33aa);
	isp_io_write_sample(&b, 5, 0x77, 1); assert(reg[1] == 0xbeef77aa);
	isp_io_write_sample(&b, 5, 1, 2); assert(reg[1] == 0xbeef77aa);   /* misaligned: no write */
	isp_io_write_sample(&b, 4, 0x01020304, 4); assert(reg[1] == 0x01020304);
	assert(isp_io_read_sample(&b, 4, 4) == 0x01020304);
	assert(isp_io_read_sample(&b, 6, 2) == 0x0102);
	apical_ext_sytem_mem[2] = 0x34; apical_ext_sytem_mem[3] = 0x12;
	assert(APICAL_READ_16(0x40102) == 0x1234 && APICAL_READ_16(0x40100 + 247) == 0);
	assert(isp_io_read_sample(&b, 5, 1) == 0x03);
	assert(isp_io_read_sample(&b, 5, 2) == -1 && isp_io_read_sample(&b, 6, 4) == -1);
	/* i2c: stubs write nothing, so the read value is the address bytes + length rule */
	b.mask = 0x1000; b.device = 0x30; b.p_control = &lk;
	assert(i2c_io_write_sample(&b, 0x1234, 0x0a0b, 2) == 0);
	assert(irq_dis == 1 && irq_en == 1);
	lk.irq_masked = 1; i2c_io_write_sample(&b, 0, 0, 1); assert(irq_dis == 1 && irq_en == 1);
	b.p_control = 0; i2c_io_write_sample(&b, 0, 0, 1);
	puts("t30_sbus_1304: PASS");
	return 0;
}
EOC
gcc -O1 -w -I$T -o $T/t $T/t.c && $T/t
