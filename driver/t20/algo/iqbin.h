/* T10 / T20 firmware, what other topics use of iqbin: IQ tables: calibration, tuning values (stab), sensor sequences.  Included by tx_isp_t20_int.h. */
#ifndef TX_ISP_T20_IQBIN_H
#define TX_ISP_T20_IQBIN_H

extern int32_t apical_get_fw(void);
extern int32_t apical_init_calibrations(int32_t mode);
extern int32_t init_stab(void);
extern char *load_isp_sequence(char sequence_idx);
extern int32_t get_calibration_description(int32_t calibration_id);
extern int32_t apical_api_calibration(uint32_t cal_id, uint32_t direction, void *data, uint32_t length, int32_t *result_out);

#endif
