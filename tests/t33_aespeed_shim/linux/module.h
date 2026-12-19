/* host shim for tests/t33_ae_speed_1581_host.c: what driver/t32/tx_isp_t32_aespeed.h takes from the kernel */
#ifndef T33_AESPEED_SHIM_MODULE_H
#define T33_AESPEED_SHIM_MODULE_H
#include <stdint.h>
#include <stddef.h>
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
#define module_param_named(n, v, t, p)	static void *const __shim_param_##n __attribute__((unused)) = &(v)
#define MODULE_PARM_DESC(n, d)		static const char __shim_desc_##n[] __attribute__((unused)) = d
#define READ_ONCE(x)			(*(volatile __typeof__(x) *)&(x))
#define ARRAY_SIZE(a)			(sizeof(a) / sizeof((a)[0]))
#define noinline			__attribute__((noinline))
#endif
