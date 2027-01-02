/* T10 / T20 firmware, what other topics use of osdep: register, memory, I2C and SPI access.  Included by tx_isp_t20_int.h. */
#ifndef TX_ISP_T20_OSDEP_BUS_H
#define TX_ISP_T20_OSDEP_BUS_H

extern int32_t apical_sbus_isp_init(void *bus_ptr);
extern int32_t APICAL_READ_32(int32_t addr);
extern int32_t APICAL_WRITE_32(int32_t addr, uint32_t value);
extern int32_t read_data(void);
extern int32_t write_data(int32_t value);
extern int32_t register_address(void *ctx, int32_t value, char direction, int32_t *result);
extern int32_t register_size(void *ctx, int32_t value, char direction, int32_t *result);
extern int32_t register_source(void *ctx, int16_t value, char direction, int32_t *result);
extern int32_t register_value(void *api, uint32_t data, char direction, uint32_t *result_out);
extern uint32_t apical_sbus_read_u8(int32_t *bus, uint32_t addr);
extern uint32_t apical_sbus_read_u16(uint32_t *dev, uint32_t addr);
extern uint32_t apical_sbus_read_u32(int32_t *base, uint32_t offset);
extern int32_t apical_sbus_write_u8(int32_t *bus, int32_t addr, char value);
extern int32_t apical_sbus_write_u16(int32_t *bus, uint32_t addr_in, int16_t value);
extern int32_t apical_sbus_write_u32(struct apical_sbus_dev *dev, uint32_t reg, uint32_t val);

#endif
