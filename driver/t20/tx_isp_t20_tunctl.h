/* T10 / T20 firmware, what other topics use of tunctl: tuning commands of the library.  Included by tx_isp_t20_int.h. */
#ifndef TX_ISP_T20_TUNCTL_H
#define TX_ISP_T20_TUNCTL_H

T20_FW_FN int32_t t20_api_stab_u8(uint32_t val, uint32_t dir, int32_t *ret, uint32_t off);
T20_FW_FN int32_t t20_api_stab_u16(uint32_t val, uint32_t dir, int32_t *ret, uint32_t off);
T20_FW_FN int32_t t20_api_stab_u32(uint32_t val, uint32_t dir, int32_t *ret, uint32_t off);
extern int32_t apical_api_init_idx_array(void);
extern int32_t apical_command(uint32_t cmd, uint32_t sub, uint32_t val, uint32_t type, uint32_t *data);
extern int32_t GET_API2FRM_IDX(void);

#endif
