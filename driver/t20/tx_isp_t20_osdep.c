/* Apical firmware of the T10 / T20: register, memory, I2C and SPI access */
#include "tx_isp_t20_int.h"

int32_t system_isp_read_32(uint32_t offset);
uint32_t system_isp_read_16(uint32_t a0);
uint32_t system_isp_read_8(uint32_t offset);
void system_isp_write_32(uint32_t offset, uint32_t value);
uint32_t spi_rw32(uint32_t sel_mask, uint32_t control, uint32_t data, uint8_t data_size);
uint32_t spi_rw48(uint32_t sel_mask, uint32_t control, uint32_t addr, uint8_t addr_size,
		  uint32_t data, uint8_t data_size);
int32_t spi_init_access(void);
uint32_t APICAL_READ_16(int32_t arg1);
uint32_t APICAL_READ_8(int32_t arg1);
int32_t I2C_write(int32_t add, char *data, int32_t size);
int32_t I2C_read(int32_t arg1, int32_t arg2, int32_t arg3);

#ifndef TX_ISP_NO_TRACE
int t20_trace_events;
module_param(t20_trace_events, int, 0644);
MODULE_PARM_DESC(t20_trace_events, "trace T20 firmware event dispatch");
#endif
static unsigned char apical_ext_sytem_mem[248];

static inline int32_t write_data_tail(uint32_t addr, uint32_t val)
{
	return APICAL_WRITE_32(addr, val);
}

/* Bus address mapping shared by every vendor apical_sbus_{read,write}_u*
 * (0x2902c..0x29a28): 0x20 clear -> 16-bit swap if 0x410 both set;
 * 0x20|0x400 -> swap both halves (0x800 selects which half goes high);
 * 0x20 only -> half-word rotate if 0x200. All shifts logical. */
static inline uint32_t apical_sbus_map_addr(uint32_t flags, uint32_t addr)
{
	uint32_t lo_sw, hi_sw;

	if (!(flags & 0x20)) {
		if ((flags & 0x410) == 0x410)
			addr = apical_byte_swap16(addr);
		return addr;
	}
	if (!(flags & 0x400)) {
		if (flags & 0x200)
			addr = (addr << 16) | (addr >> 16);
		return addr;
	}
	lo_sw = apical_byte_swap16(addr);
	hi_sw = apical_byte_swap16(addr >> 16);
	if (flags & 0x800)
		return (lo_sw << 16) | hi_sw;
	return (hi_sw << 16) | lo_sw;
}

typedef int32_t (*sbus_write_fn)(int32_t *dev, uint32_t addr, uint32_t val, uint32_t size);

/* WHOLE_DRIVER_CANDIDATE fn_0000000000017840 origin=model_output original=isp_io_write_sample */
int32_t isp_io_write_sample(int32_t bus, int32_t addr, int32_t value, char sample_size)
{
    uint32_t size = (uint32_t)sample_size & 0xff;
    int32_t word_addr;
    int32_t shift;
    int32_t mask;
    int32_t val;

	if ((uint32_t)bus == 0x2108 || (uint32_t)addr == 0x2108)
		t20fw_trace("T20FW isp_write bus=%p addr=0x%x val=0x%x size=%u\n",
		       (void *)bus, addr, value, size);

    if (size == 2) {
        if ((addr & 1) == 0) {
            word_addr = addr & 0xfffffffc;
            val = APICAL_READ_32(word_addr);
            shift = (addr & 2) << 3;
            mask = 0xffff;
            return APICAL_WRITE_32(word_addr, (val & ~(mask << (shift & 0x1f))) | (value << (shift & 0x1f)));
        }
        return 0;	/* misaligned: no write (stock 0x16f08, openimp #1957) */
    }
    if (size == 4) {
        if ((addr & 3) == 0)
            return APICAL_WRITE_32(addr, value);
        return 0;	/* misaligned: no write (stock 0x16f28) */
    }
    if (size == 1) {
        word_addr = addr & 0xfffffffc;
        val = APICAL_READ_32(word_addr);
        shift = (addr & 3) << 3;
        mask = 0xff;
        return APICAL_WRITE_32(word_addr, (val & ~(mask << (shift & 0x1f))) | (value << (shift & 0x1f)));
    }
    if (size == 2) {
        word_addr = addr & 0xfffffffc;
        val = APICAL_READ_32(word_addr);
        shift = (addr & 2) << 3;
        mask = 0xffff;
        return APICAL_WRITE_32(word_addr, (val & ~(mask << (shift & 0x1f))) | (value << (shift & 0x1f)));
    }
    return APICAL_WRITE_32(addr, value);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001794c origin=model_output original=isp_io_read_sample */
uint32_t isp_io_read_sample(int32_t unused_dev, int32_t addr, char sample_size)
{
    uint32_t size = (uint8_t)sample_size;

    if (size == 2) {
        if (addr & 1)
            return 0xffffffff;
        return APICAL_READ_16(addr);
    }

    if (size == 4) {
        if (addr & 3)
            return 0xffffffff;
        return APICAL_READ_32(addr);
    }

    if (size == 1)
        return APICAL_READ_8(addr);

    /* any other size: 32-bit read, unaligned address unchecked (vendor 0x168ec) */
    return APICAL_READ_32(addr);
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000179e8 origin=model_output original=apical_sbus_isp_init */
int32_t apical_sbus_isp_init(void *bus_ptr)
{
	struct t20_sbus *bus = bus_ptr;

	*(uintptr_t *)&bus->read_sample = (uintptr_t)&isp_io_read_sample;
	*(uintptr_t *)&bus->write_sample = (uintptr_t)&isp_io_write_sample;
	return (int32_t)(uintptr_t)&isp_io_write_sample;
}

/*
 * The bus owner may already run with the ISP interrupts masked
 * (irq_masked set in its control block); only then the sample
 * transfer is not bracketed by disable/enable here.
 */
static inline void t20_sbus_irq_disable(struct t20_sbus_lock *lock)
{
	if (lock && !lock->irq_masked)
		system_hw_interrupts_disable();
}

static inline void t20_sbus_irq_enable(struct t20_sbus_lock *lock)
{
	if (lock && !lock->irq_masked)
		system_hw_interrupts_enable();
}

/* register address bytes on the wire, from the bus mode flags */
static inline uint32_t t20_sbus_i2c_addr_size(uint32_t mask)
{
	if (mask & 0x1000)
		return 0;
	if (mask & 0x10)
		return 2;
	if (mask & 0x20)
		return 4;
	return 1;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000017a10 origin=model_output original=i2c_io_read_sample */
/* OEM 0x17240 (apical_sbus_i2c read_sample): 0 on a bus error */
uint32_t i2c_io_read_sample(struct t20_sbus *bus, uint32_t addr,
			    uint8_t sample_size)
{
	uint8_t device = bus->device;
	struct t20_sbus_lock *lock = bus->p_control;
	uint32_t addr_size = t20_sbus_i2c_addr_size(bus->mask);
	uint8_t buf[8];
	uint32_t sample;
	uint32_t i;
	int32_t err;

	/* #1098: callers read 1..4 bytes; never more than buf[] holds */
	if (sample_size > 4)
		return 0;

	/* register address, LSB first */
	for (i = 0; i < addr_size; i++) {
		buf[i] = addr;
		addr >>= 8;
	}

	t20_sbus_irq_disable(lock);
	err = 0;
	if (addr_size)
		err = I2C_write(device, (char *)buf, addr_size);
	if (!err)
		err = I2C_read(device, (uintptr_t)buf, sample_size);
	t20_sbus_irq_enable(lock);

	if (err)
		return 0;

	/* sample bytes arrive LSB first */
	sample = 0;
	while (sample_size--)
		sample = (sample << 8) + buf[sample_size];

	return sample;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000017b60 origin=fragment_seed original=i2c_io_write_sample */
/* OEM 0x17390 (apical_sbus_i2c write_sample) */
void i2c_io_write_sample(struct t20_sbus *bus, uint32_t addr, uint32_t sample,
			 uint8_t sample_size)
{
	struct t20_sbus_lock *lock = bus->p_control;
	uint32_t addr_size = t20_sbus_i2c_addr_size(bus->mask);
	uint8_t buf[8];
	uint32_t i;

	/* #1959 N-02: callers write 1..4 bytes; never more than buf[] holds */
	if (sample_size > 4)
		return;

	/* register address, then the sample, both LSB first */
	for (i = 0; i < addr_size; i++) {
		buf[i] = addr;
		addr >>= 8;
	}
	for (i = 0; i < sample_size; i++) {
		buf[addr_size + i] = sample;
		sample >>= 8;
	}

	t20_sbus_irq_disable(lock);
	I2C_write(bus->device, (char *)buf, addr_size + sample_size);
	t20_sbus_irq_enable(lock);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000017c6c origin=model_output original=apical_sbus_i2c_init */
int32_t apical_sbus_i2c_init(void *bus_ptr)
{
	struct t20_sbus *bus = bus_ptr;

	bus->read_sample = i2c_io_read_sample;
	bus->write_sample = i2c_io_write_sample;
	return (int32_t)(uintptr_t)&i2c_io_write_sample;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000017ca0 origin=fragment_seed original=spi_io_write_sample */
/* OEM 0x174d0 (apical_sbus_spi write_sample) */
void spi_io_write_sample(struct t20_sbus *bus, uint32_t addr, uint32_t sample,
			 uint8_t sample_size)
{
	uint32_t mask = bus->mask;
	uint32_t sel_mask = 1u << bus->device;
	struct t20_sbus_lock *lock = bus->p_control;
	uint8_t addr_size;

	if (sample_size == 4) {
		/* 4-byte sample: address and data go out as two fields */
		if (mask & 0x8)
			addr_size = 1;
		else if (mask & 0x10)
			addr_size = 2;
		else if (mask & 0x20)
			addr_size = 4;
		else
			addr_size = 0;

		t20_sbus_irq_disable(lock);
		spi_rw48(sel_mask, bus->control, addr, addr_size, sample, 4);
	} else {
		/* address and data packed into one 32-bit word */
		if ((mask & 0x8400) == 0x8000)
			addr >>= 1;

		if (mask & 0x10000) {
			if (mask & 0x10)
				sample <<= 16;
			else if (mask & 0x8)
				sample <<= 8;
			else
				return;
		} else if (mask & 0x2) {
			addr <<= 16;
		} else if (mask & 0x1) {
			addr <<= 8;
		} else {
			return;
		}

		addr |= sample;
		if (mask & 0x4000)
			addr = ~addr;

		t20_sbus_irq_disable(lock);
		spi_rw32(sel_mask, bus->control, addr, sample_size);
	}

	t20_sbus_irq_enable(lock);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000017e74 origin=model_output original=spi_io_read_sample */
/* OEM 0x176a4 (apical_sbus_spi read_sample); 0xffffffff = unsupported bus mode */
uint32_t spi_io_read_sample(struct t20_sbus *bus, uint32_t addr,
			    uint8_t sample_size)
{
	uint32_t mask = bus->mask;
	uint32_t sel_mask = 1u << bus->device;
	struct t20_sbus_lock *lock = bus->p_control;
	uint8_t addr_size;
	uint32_t data;

	if ((mask & 0x8400) == 0x8000)
		addr >>= 1;

	/* read flag: bit 7 of the address byte, or bit 15 of a 16-bit address */
	if (mask & 0x2000) {
		if (mask & 0x8)
			addr |= 0x80;
		else if ((mask & 0x410) == 0x410)
			addr |= 0x80;
		else if ((mask & 0x410) == 0x10)
			addr |= 0x8000;
	}

	if (sample_size == 4) {
		if (mask & 0x8)
			addr_size = 1;
		else if (mask & 0x10)
			addr_size = 2;
		else if (mask & 0x20)
			addr_size = 4;
		else
			addr_size = 0;

		t20_sbus_irq_disable(lock);
		data = spi_rw48(sel_mask, bus->control, addr, addr_size, 0, 4);
		t20_sbus_irq_enable(lock);
		return data;
	}

	if (mask & 0x10000) {
		/* data comes back in the upper half of the word */
		if (mask & 0x4000)
			addr = ~addr;
		if (!(mask & 0x18))
			return 0xffffffff;

		t20_sbus_irq_disable(lock);
		data = spi_rw32(sel_mask, bus->control, addr, sample_size) >> 16;
		t20_sbus_irq_enable(lock);
	} else {
		if (mask & 0x2)
			addr <<= 16;
		else if (mask & 0x1)
			addr <<= 8;
		else
			return 0xffffffff;

		if (mask & 0x4000)
			addr = ~addr;

		t20_sbus_irq_disable(lock);
		data = spi_rw32(sel_mask, bus->control, addr, sample_size);
		t20_sbus_irq_enable(lock);
		if (data == 0xffffffff)
			return data;
	}

	if (sample_size == 1)
		data &= 0xff;
	else if (sample_size == 2)
		data &= 0xffff;

	return data;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001816c origin=model_output original=apical_sbus_spi_init */
int32_t apical_sbus_spi_init(void *bus_ptr)
{
	struct t20_sbus *bus = bus_ptr;

	bus->read_sample = spi_io_read_sample;
	bus->write_sample = spi_io_write_sample;
	return spi_init_access();
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000018930 origin=model_output original=APICAL_READ_32 */
int32_t APICAL_READ_32(int32_t addr)
{
	/* OEM 0x18930 uses the same 0x1ffff MMIO boundary as the
	 * 8/16-bit accessors. */
	if ((uint32_t)addr < 0x1ffffu)
		return system_isp_read_32(addr);

	/* #1098: 4 bytes must fit the 248-byte ext memory (OEM: < 0xf8,
	 * a 3-byte over-read at 0xf5..0xf7) */
	if ((uint32_t)(addr - 0x40100) > 0xf8u - 4u)
		return 0;

	{
		int32_t i = 4;
		int32_t val = 0;
		uint8_t *base = (void *)((uintptr_t)apical_ext_sytem_mem + addr - 0x40100);

		while (i-- > 0)
			val = (val << 8) | base[i];
		return val;
	}
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000189b0 origin=model_output original=APICAL_READ_16 */
uint32_t APICAL_READ_16(int32_t addr)
{
	uint32_t offset;

    if ((uint32_t)addr < 0x1ffffu)
        return system_isp_read_16(addr);

	offset = (uint32_t)(addr - 0x40100);
	/* #1098: 2 bytes must fit (OEM: < 0xf8, 1-byte over-read at 0xf7) */
	if (offset > 0xf8u - 2u)
        return 0;

	return ((uint32_t)apical_ext_sytem_mem[offset + 1] << 8) |
	       (uint32_t)apical_ext_sytem_mem[offset];
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000018a20 origin=model_output original=APICAL_READ_8 */
uint32_t APICAL_READ_8(int32_t addr)
{
    if ((uint32_t)addr < 0x1ffffu)
        return system_isp_read_8(addr);

    if ((uint32_t)(addr - 0x40100) >= 0xf8u)
        return 0;

    return (uint32_t)apical_ext_sytem_mem[(uint32_t)(addr - 0x40100)];
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000018a70 origin=model_output original=APICAL_WRITE_32 */
int32_t APICAL_WRITE_32(int32_t addr, uint32_t value)
{
	uint32_t offset;
	int32_t i;

	if ((uint32_t)addr == 0x2108)
		t20fw_trace("T20FW apical_write32 addr=0x%x val=0x%x system_write=%p\n",
		       addr, value, system_isp_write_32);

    if ((uint32_t)addr < 0x1ffffu) {
		system_isp_write_32((uint32_t)addr, value);
		return 0;
	}

	offset = (uint32_t)(addr - 0x40100);
	if (offset > 0xf8u - 4u)	/* #1959 N-02: stock writes up to 3 bytes behind */
		return 0;

	for (i = 0; i < 4; i++) {
		apical_ext_sytem_mem[offset + i] = (uint8_t)value;
		value >>= 8;
	}

	return i;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000018ba0 origin=model_output original=read_data */
int32_t read_data(void)
{
	int32_t (*fn)(int32_t);
	int32_t r1, r2, r3, r4;

	fn = (int32_t (*)(int32_t))APICAL_READ_32;
	r1 = fn(0x2048);
	r2 = fn(0x2048);
	r3 = fn(0x2048);
	r4 = fn(0x204c);

	/* OEM 0x17ac0: the third 0x2048 read supplies bits 15:8 (>> 0x18 << 8), the 0x204c read bits 7:0 (& 0xff);
	 * the open version had the two swapped and used arithmetic shifts (OEM: srl). */
	return (((uint32_t)r1 >> 8) << 0x18) | (r2 & 0xff0000) | (r4 & 0xff) | (((uint32_t)r3 >> 0x18) << 8);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000018c30 origin=model_output original=write_data */
int32_t write_data(int32_t value)
{
	uint32_t v;

	v = APICAL_READ_32(0x2048);
	APICAL_WRITE_32(0x2048, (v & 0xffff00ffu) | (((uint32_t)value >> 24) << 8));

	v = APICAL_READ_32(0x2048);
	APICAL_WRITE_32(0x2048, (v & 0xff00ffffu) | ((uint32_t)value & 0xff0000u));

	v = APICAL_READ_32(0x2048);
	APICAL_WRITE_32(0x2048, (v & 0x00ffffffu) | (((uint32_t)value >> 8) << 24));

	v = APICAL_READ_32(0x204c);
	return write_data_tail(0x204c, (v & 0xffffff00u) | ((uint32_t)value & 0xffu));
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001d090 origin=model_output original=register_address */
int32_t register_address(void *ctx, int32_t value, char direction, int32_t *result)
{
    uint32_t dir = (uint32_t)direction & 0xff;

    /* OEM T10 module 0x1bfb0: SET (0) stores the address, GET (1) returns it, any
     * other direction returns 2.  The reconstruction had SET and "other"
     * swapped.  The OEM clears *result first on every path (sw zero in the
     * delay slot of the first branch), also for the invalid direction
     * (openimp #621). */
    *result = 0;
    if (dir == 0) {
        ((struct t20_isp_ctx *)ctx)->general.register_address = value;
    } else if (dir == 1) {
        *result = ((struct t20_isp_ctx *)ctx)->general.register_address;
    } else {
        return 2;
    }

    return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001d0c4 origin=model_output original=register_size */
int32_t register_size(void *ctx, int32_t value, char direction, int32_t *result)
{
    uint32_t type = (uint32_t)(uint8_t)direction;
    *result = 0;

    if (type != 0) {
        if (type != 1)
            return 2;
        *result = ((struct t20_isp_ctx *)ctx)->general.register_size;
        return 0;
    }

    if ((uint32_t)(value - 8) >= 25 || (int32_t)(0x80800080u << ((value - 8) & 0x1f)) >= 0) {
        *result = 1;
        return 5;
    }

    ((struct t20_isp_ctx *)ctx)->general.register_size = (uint16_t)value;
    return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001d128 origin=model_output original=register_source */
int32_t register_source(void *ctx, int16_t value, char direction, int32_t *result)
{
	struct t20_isp_ctx *isp = ctx;
	uint32_t dir = (uint32_t)direction & 0xff;

	/* OEM clears *result on every path, also for an invalid direction (openimp #621) */
	*result = 0;
	if (dir == 0) {
		isp->general.register_source = value;
	} else if (dir == 1) {
		*result = isp->general.register_source;
	} else {
		return 2;
	}

	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001d15c origin=model_output original=register_value */
int32_t register_value(void *api, uint32_t data, char direction, uint32_t *result_out)
{
	struct t20_isp_ctx *isp = api;
	uint32_t reg_id;
	struct t20_sbus *bus;
	uint32_t addr;
	uint32_t size;

	reg_id = isp->general.register_source;
	*result_out = 0;

	if (reg_id == 0x5d) {
		bus = &isp->general.sbus;
	} else if (reg_id == 0x5e) {
		bus = &isp->sensor.isp_sbus;
		isp->general.register_size = 0x10;
	} else if (reg_id == 0x5b) {
		bus = &isp->sensor.ctrl.sbus;
	} else {
		*result_out = 1;
		return 5;
	}

	addr = isp->general.register_address;
	if (bus->mask & 0x8000)
		addr <<= 1;

	if (direction != 0) {
		if (direction != 1)
			return 2;

		size = isp->general.register_size;
		if (size == 0x10) {
			*result_out = apical_sbus_read_u16((void *)bus, addr);
			return 0;
		}
		if (size == 0x20) {
			*result_out = apical_sbus_read_u32((void *)bus, addr);
			return 0;
		}
		if (size == 8) {
			*result_out = apical_sbus_read_u8((void *)bus, addr);
			return 0;
		}
		*result_out = (uint32_t)(uint8_t)direction;
		return 5;
	}

	size = isp->general.register_size;
	if (size == 0x10) {
		apical_sbus_write_u16((void *)bus, addr, (uint16_t)data);
		return 0;
	}
	if (size == 0x20) {
		apical_sbus_write_u32((void *)bus, addr, data);
		return 0;
	}
	if (size == 8) {
		apical_sbus_write_u8((void *)bus, addr, (char)data);
		return 0;
	}
	*result_out = 1;
	return 5;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000029700 origin=model_output original=mem_read_u16 */
uint32_t mem_read_u16(uintptr_t addr)
{
    if ((addr & 1) == 0)
        return *(uint16_t *)addr;
    return ((uint32_t)(*(uint8_t *)(addr + 1)) << 8) | (uint32_t)(*(uint8_t *)addr);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000029728 origin=model_output original=mem_read_u32 */
/*
 * Read a little-endian 32-bit word from a possibly unaligned address.  The
 * T10/T20 core has no unaligned word load, so the vendor (T10 0x28648, T20
 * 0x28dc8) combines the largest aligned pieces: one word at offset 0, two
 * halfwords at offset 2, byte + halfword + byte at the odd offsets.
 */
uint32_t mem_read_u32(uint32_t *word)
{
	const uint8_t *addr = (const uint8_t *)word;
	unsigned int offset = (uintptr_t)word & 3;

	if (offset == 0)
		return *word;

	if (offset == 2)
		return t20_load_u16(addr) | (uint32_t)t20_load_u16(addr + 2) << 16;

	return addr[0] | (uint32_t)t20_load_u16(addr + 1) << 8 | (uint32_t)addr[3] << 24;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000029788 origin=model_output original=mem_write_u16 */
void *mem_write_u16(uint8_t *addr, int16_t value)
{
	uint32_t val = (uint32_t)value & 0xffff;
	uint32_t result = (uint32_t)addr & 1;

	if (result == 0) {
		*(uint16_t *)addr = (uint16_t)val;
	} else {
		addr[0] = (uint8_t)val;	/* vendor 0x28e28 (T10 0x286a8): sb 0(a0), sb 1(a0) (openimp #1536) */
		addr[1] = (uint8_t)(val >> 8);
	}

	return (void *)result;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000297ac origin=fragment_seed original=mem_write_u32 */
/*
 * Store a little-endian 32-bit word at a possibly unaligned address, in the
 * same aligned pieces as mem_read_u32 (vendor T10 0x286cc, T20 0x28e4c;
 * openimp #631).  The return value is a leftover register of the vendor
 * code that no caller reads: value >> 8, or the offset on the offset 2 path.
 */
void *mem_write_u32(uintptr_t dest, uint32_t value)
{
	uint8_t *addr = (uint8_t *)dest;
	unsigned int offset = dest & 3;

	if (offset == 0) {
		t20_store_u32(addr, value);
	} else if (offset == 2) {
		t20_store_u16(addr, value);
		t20_store_u16(addr + 2, value >> 16);
		return (void *)(uintptr_t)offset;
	} else {
		addr[0] = value;
		t20_store_u16(addr + 1, value >> 8);
		addr[3] = value >> 24;
	}

	return (void *)(uintptr_t)(value >> 8);
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000297fc origin=model_output original=apical_sbus_read_u8 */
uint32_t apical_sbus_read_u8(int32_t *bus, uint32_t addr)
{
	int32_t flags = *bus;
	uint32_t (*read_fn)(int32_t *, uint32_t, uint32_t);

	if (!(flags & 1))
		return 0xff;

	read_fn = (uint32_t (*)(int32_t *, uint32_t, uint32_t))bus[4];

	if (!(flags & 0x20)) {
		if ((flags & 0x410) == 0x410)
			addr = apical_byte_swap16(addr);
	} else if (!(flags & 0x400)) {
		if (flags & 0x200)
			addr = (addr << 0x10) | (addr >> 0x10);
	} else {
		uint32_t lo = addr & 0xffff;
		uint32_t hi = addr >> 0x10;
		uint32_t lo_sw = apical_byte_swap16(lo);
		uint32_t hi_sw = apical_byte_swap16(hi);

		if (!(flags & 0x800))
			addr = (hi_sw << 0x10) | lo_sw;
		else
			addr = hi_sw | (lo_sw << 0x10);
	}

	return ((uintptr_t (*)(uintptr_t, uintptr_t, uintptr_t))read_fn)((uintptr_t)(bus), (uintptr_t)(addr), (uintptr_t)(1)) & 0xff;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000298c0 origin=model_output original=apical_sbus_read_u16 */
uint32_t apical_sbus_read_u16(uint32_t *dev, uint32_t addr)
{
    uint32_t flags = *dev;
    uint32_t val;

    if (!(flags & 2)) {
        if (!(flags & 0xc0)) {
            uint32_t lo = apical_sbus_read_u8(dev, addr);
            uint32_t hi = apical_sbus_read_u8(dev, addr + 1);
            if (!(*dev & 0x100))
                hi <<= 8;
            else
                lo <<= 8;
            return (hi | lo) & 0xffff;
        }
        return 0xffff;
    }

    if (!(flags & 0x20)) {
        if ((flags & 0x410) == 0x410) {
            uint32_t t = addr & 0xffff;
            val = ((t << 8) | (t >> 8)) & 0xffff;
        } else {
            val = addr;
        }
    } else if (!(flags & 0x400)) {
        if (flags & 0x200)
            val = (addr >> 16) | (addr << 16);
        else
            val = addr;
    } else {
        uint32_t lo = addr & 0xffff;
        uint32_t hi = addr >> 16;
        uint32_t lo_sw = ((lo << 8) | (lo >> 8)) & 0xffff;
        uint32_t hi_sw = ((hi << 8) | (hi >> 8)) & 0xffff;
        if (flags & 0x800)
            lo_sw <<= 16;
        else
            hi_sw <<= 16;
        val = hi_sw | lo_sw;
    }

    uint32_t result = ((uint32_t (*)(uint32_t *, uint32_t, uint32_t))
                       (dev[4]))(dev, val, 2);

    /* vendor 0x291d0: andi 0xffff before the optional byte swap */
    result &= 0xffff;
    if (*dev & 0x100)
        return ((result << 8) | (result >> 8)) & 0xffff;

    return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000029a20 origin=model_output original=apical_sbus_read_u32 */
uint32_t apical_sbus_read_u32(int32_t *base, uint32_t offset)
{
	int32_t flags = *base;
	uint32_t *reg = offset;
	uint32_t result;

	if (offset == 0x2108)
		t20fw_trace("T20FW sbus_read32 bus=%p flags=0x%x read=%p\n",
		       base, flags, (void *)base[4]);

	if ((flags & 4) == 0) {
		uint32_t lo;
		uint32_t hi;
		uint32_t hi_off;

		if ((flags & 0x80) == 0) {
			lo = apical_sbus_read_u16(base, offset);
			hi_off = 1;
			if ((*base & 0x40) == 0)
				hi_off = 2;
			hi = apical_sbus_read_u16(base, hi_off + (uintptr_t)reg);
			if ((*base & 0x200) == 0)
				hi <<= 16;
			else
				lo <<= 16;
			return hi | lo;
		}
		result = 0xffffffff;
	} else {
		uint32_t bus_tmp;

		if ((flags & 0x20) == 0) {
			bus_tmp = (uint32_t)base;
			if ((flags & 0x410) == 0x410) {
				uint32_t t = (uintptr_t)reg & 0xffff;
				reg = ((t << 8) | (t >> 8)) & 0xffff;
				bus_tmp = (uint32_t)base;
			}
		} else if ((flags & 0x400) == 0) {
			bus_tmp = (uint32_t)base;
			if ((flags & 0x200) != 0)
				reg = ((uintptr_t)reg >> 16) | ((uintptr_t)reg << 16);
		} else {
			uint32_t addr_lo = (uintptr_t)reg & 0xffff;
			uint32_t addr_hi = (uintptr_t)reg >> 16;
			uint32_t swap_lo = ((addr_lo << 8) | (addr_lo >> 8)) & 0xffff;
			uint32_t swap_hi = ((addr_hi << 8) | (addr_hi >> 8)) & 0xffff;

			if ((flags & 0x800) == 0)
				swap_hi <<= 16;
			else
				swap_lo <<= 16;

			reg = swap_hi | swap_lo;
			bus_tmp = (uint32_t)base;
		}

		result = ((uint32_t (*)(int32_t *, uint32_t, uint32_t))(*(int32_t *)(base + 4)))(base, reg, 4);
		flags = *base;

		if ((flags & 0x100) != 0) {
			uint32_t res_lo = result & 0xffff;
			uint32_t res_hi = result >> 16;
			uint32_t res_swap_lo = ((res_lo << 8) | (res_lo >> 8)) & 0xffff;
			uint32_t res_swap_hi = ((res_hi << 8) | (res_hi >> 8)) & 0xffff;

			if ((flags & 0x200) == 0)
				res_swap_hi <<= 16;
			else
				res_swap_lo <<= 16;

			return res_swap_hi | res_swap_lo;
		}

		if ((flags & 0x200) != 0)
			return (result << 16) | (result >> 16);

		return result;
	}

	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000029e74 origin=model_output original=apical_sbus_write_u8 */
int32_t apical_sbus_write_u8(int32_t *bus, int32_t addr, char value)
{
	/* Vendor 0x296a4: every enabled path tail-calls the bus write
	 * callback (bus + 0x14) with (bus, mapped address, sample, 1). */
	uint32_t flags = (uint32_t)*bus;
	int32_t write_fn = bus[5];
	uint32_t mapped;

	if (!(flags & 1))
		return (int32_t)flags;

	mapped = apical_sbus_map_addr(flags, (uint32_t)addr);
	if (mapped == 0x2108 || write_fn == 0)
		t20fw_trace("T20FW sbus_write8 bus=%p addr=0x%x val=0x%x fn=%p\n",
		       bus, mapped, (uint32_t)(uint8_t)value, (void *)write_fn);

	return ((sbus_write_fn)write_fn)(bus, mapped, (uint32_t)(uint8_t)value, 1);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000029f28 origin=model_output original=apical_sbus_write_u16 */
int32_t apical_sbus_write_u16(int32_t *bus, uint32_t addr_in, int16_t value)
{
	/* Vendor 0x29758. */
	uint32_t flags = (uint32_t)*bus;
	uint32_t val = (uint32_t)(uint16_t)value;

	if (addr_in == 0x2108 || bus[5] == 0)
		t20fw_trace("T20FW sbus_write16 bus=%p addr=0x%x val=0x%x fn=%p\n",
		       bus, addr_in, val, (void *)bus[5]);

	if (!(flags & 0x2)) {
		uint32_t first = val & 0xff;
		uint32_t second = (val >> 8) & 0xff;

		if (flags & 0xc0)
			return (int32_t)flags;
		if (flags & 0x100) {
			first = (val >> 8) & 0xff;
			second = val & 0xff;
		}
		apical_sbus_write_u8(bus, (int32_t)addr_in, (char)first);
		return apical_sbus_write_u8(bus, (int32_t)(addr_in + 1), (char)second);
	}

	if (flags & 0x100)
		val = apical_byte_swap16(val);

	return ((sbus_write_fn)bus[5])(bus, apical_sbus_map_addr(flags, addr_in), val, 2);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002a0b0 origin=model_output original=apical_sbus_write_u32 */
int32_t apical_sbus_write_u32(struct apical_sbus_dev *dev, uint32_t reg, uint32_t val)
{
	/* Vendor 0x298e0. */
	uint32_t flags = dev->flags;

	if (reg == 0x2108 || dev->write_fn == 0)
		t20fw_trace("T20FW sbus_write32 bus=%p reg=0x%x val=0x%x fn=%p\n",
		       dev, reg, val, (void *)dev->write_fn);

	if ((flags & 0x4) == 0) {
		uint32_t first = val & 0xffff;
		uint32_t second = val >> 16;
		uint32_t off;

		if (flags & 0x80)
			return (int32_t)flags;
		if (flags & 0x200) {
			first = val >> 16;
			second = val & 0xffff;
		}
		apical_sbus_write_u16((int32_t *)dev, reg, (int16_t)first);
		off = (dev->flags & 0x40) ? 1 : 2;
		return apical_sbus_write_u16((int32_t *)dev, reg + off, (int16_t)second);
	}

	if (flags & 0x100) {
		uint32_t lo_sw = apical_byte_swap16(val);
		uint32_t hi_sw = apical_byte_swap16(val >> 16);

		if (flags & 0x200)
			val = (lo_sw << 16) | hi_sw;
		else
			val = (hi_sw << 16) | lo_sw;
	} else if (flags & 0x200) {
		val = (val << 16) | (val >> 16);
	}

	return ((uint32_t (*)(struct apical_sbus_dev *, uint32_t, uint32_t, uint32_t))dev->write_fn)(
		dev, apical_sbus_map_addr(flags, reg), val, 4);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002a28c origin=model_output original=apical_sbus_write_data_u8 */
int32_t apical_sbus_write_data_u8(int32_t *dev, int32_t addr, void *buf, int32_t count)
{
	/* The OEM index is a pointer-typed counter (int32_t *). */
	int32_t *i = 0;
	int32_t result;

	while (i < count) {
		apical_sbus_write_u8(dev, (uintptr_t)i + addr, *(uint8_t *)((char *)buf + (uintptr_t)i));
		i++;
	}
	result = (i < count) ? 1 : 0;
	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002a310 origin=model_output original=apical_sbus_write_data_u16 */
int32_t apical_sbus_write_data_u16(int32_t *dev, uint32_t addr, void *data, int32_t count)
{
	int32_t flags = *dev;
	uint32_t step = (flags & 0x40) ? 1 : 2;
	uint32_t cur_addr = addr;
	int32_t *i = 0;
	int32_t result;
	uint16_t val;

	if ((int32_t)(uintptr_t)data & 1) {
		while (i < count) {
			result = 1;
			val = *(uint16_t *)((char *)data + ((uintptr_t)i << 1));
			apical_sbus_write_u16(dev, cur_addr, val);
			cur_addr += step;
			i++;
		}
	} else {
		while (i < count) {
			result = (uintptr_t)i << 1;
			val = *(uint16_t *)((char *)data + ((uintptr_t)i << 1));
			apical_sbus_write_u16(dev, cur_addr, val);
			cur_addr += step;
			i++;
		}
	}

	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002a410 origin=model_output original=apical_sbus_write_data_u32 */
int32_t apical_sbus_write_data_u32(uint32_t *dev, uint32_t reg, void *buf, int32_t count)
{
	uint32_t flags = *dev;
	uint32_t step;
	int32_t i;
	uint32_t result;

	if ((flags & 0x80) == 0) {
		step = 2;
		if ((flags & 0x40) == 0)
			step = 4;
	} else {
		step = 1;
	}

	i = 0;

	if (((uintptr_t)buf & 3) != 0) {
		while (i < count) {
			uint32_t val = mem_read_u32((uint32_t *)((char *)buf + ((uintptr_t)i << 2)));
			apical_sbus_write_u32(dev, reg, val);
			reg += step;
			i++;
		}
		result = (i < count) ? 1 : 0;
	} else {
		while (i < count) {
			uint32_t val = *(uint32_t *)((char *)buf + ((uintptr_t)i << 2));
			apical_sbus_write_u32(dev, reg, val);
			reg += step;
			i++;
		}
		result = (uint32_t)i << 2;
	}

	return (int32_t)result;
}
