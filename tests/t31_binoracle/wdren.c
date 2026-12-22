/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "wdren": the WDR state word (sensor_info word 0x17, +0x5c) of tisp_s_wdr_en,
 * tisp_g_wdr_en and tisp_top_param_array_get (driver/t31/tx_isp_tuning.c, extracted) vs the vendor module
 * (openimp #1762).  The per-block *_wdr_en callees and the register accessors are recorded as CALLS. */
#include <stdint.h>
#include <string.h>
#define EINVAL 22
typedef uint32_t u32;
static inline void pr_info(const char *f, ...) { (void)f; }
static inline void pr_warn(const char *f, ...) { (void)f; }
static inline void pr_err(const char *f, ...) { (void)f; }
static inline void pr_debug(const char *f, ...) { (void)f; }
static inline void udelay(unsigned long us) { (void)us; }
#define TISP_SI_WORD_WDR_CACHE 0x17
struct tisp_sensor_info_blob { u32 words[0x60 / sizeof(u32)]; };
static inline u32 tisp_si_wdr_cache(const struct tisp_sensor_info_blob *info) { return info->words[TISP_SI_WORD_WDR_CACHE]; }
static inline void tisp_si_set_word(struct tisp_sensor_info_blob *info, unsigned int idx, u32 value) { info->words[idx] = value; }
struct tisp_sensor_info_blob sensor_info;
uint32_t wdr_bank[32];                  /* vendor tparams+0x111c0: the active bank's 32 bypass flags */
void *tparams_active = wdr_bank, *tparams_day;
static u32 tisp_apply_debug_top_bypass_overrides(u32 v, const char *who) { (void)who; return v; }
extern u32 system_reg_read(u32 reg);
extern void system_reg_write(u32 reg, u32 val);
extern int tisp_dpc_wdr_en(int), tisp_lsc_wdr_en(int), tisp_gamma_wdr_en(int), tisp_sharpen_wdr_en(int),
	tisp_ccm_wdr_en(int), tisp_bcsh_wdr_en(int), tisp_rdns_wdr_en(int), tisp_adr_wdr_en(int),
	tisp_defog_wdr_en(int), tisp_mdns_wdr_en(int), tisp_dmsc_wdr_en(int), tisp_ae_wdr_en(int),
	tisp_sdns_wdr_en(int), tiziano_clm_init(void), tiziano_ydns_init(void);
#include "t31_extract.h"
int bo_g_wdr_en(void *p) { return tisp_g_wdr_en(p); }
int bo_top_param_array_get(void *o, void *n) { return tisp_top_param_array_get(o, n); }
int bo_s_wdr_en(int en) { return tisp_s_wdr_en(en); }
