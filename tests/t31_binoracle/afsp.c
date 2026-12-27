/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "afsp": tisp_af_set_par_cfg
 * (driver/t31, extracted) vs the vendor tx-isp-t31.ko (openimp #2039). */
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <errno.h>
typedef uint32_t u32;
#define pr_err(...) do { } while (0)
#define pr_warn(...) do { } while (0)
extern int tisp_af_param_array_set(int id, void *in, int *size);
#include "t31_extract.h"
int bo_afset(void *in) { return tisp_af_set_par_cfg(in); }
