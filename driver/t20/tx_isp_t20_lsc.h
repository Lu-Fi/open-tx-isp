/* T10 / T20 firmware, what other topics use of lsc: lens shading.  Included by tx_isp_t20_int.h. */
#ifndef TX_ISP_T20_LSC_H
#define TX_ISP_T20_LSC_H

extern int32_t mesh_shading_modulate_strength(int32_t *fsm_ptr);
extern int32_t shading_mesh_load(int32_t mode);
T20_FW_FN void t20_mesh_scale_hw_apply(void);

#endif
