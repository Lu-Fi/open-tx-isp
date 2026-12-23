/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Kernel shim for the t33_binoracle host build of kernel-only T32 driver files (openimp #539): just enough of
 * the Linux 4.4.94 API for driver/t32/tx_isp_t32_funcs.c to compile for mipsel without kernel headers.  The
 * <linux/...> files next to it all include this header (build_emu.sh adds -I kshim).
 *
 * Faithful part (what the oracle blocks compare): the clock and gpio inlines are written as in Linux 4.4
 * include/linux/clk.h (clk_prepare_enable, clk_disable_unprepare) and include/asm-generic/gpio.h
 * (gpio_direction_input / _output, gpio_set_debounce over gpio_to_desc + gpiod_*; gpio_is_valid with the generic
 * ARCH_NR_GPIOS 512), which is also what the vendor object shows (private_clk_prepare_enable 0x248,
 * private_gpio_direction_output 0x19c, _input 0x5a0, private_gpio_set_debounce 0x5d0).
 * Everything else is a plain extern so that the file parses; do not build proofs on those (the kernel has
 * inlines / macros there: mdelay, i2c_get_clientdata, ...).
 */
#ifndef T32_KSHIM_H
#define T32_KSHIM_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdarg.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int8_t s8;
typedef int16_t s16;
typedef int32_t s32;
typedef int64_t s64;

struct device;
struct clk;
struct module;
struct gpio_desc;
struct platform_device;
struct seq_file;
struct work_struct;
struct i2c_adapter;
struct i2c_client;
struct i2c_msg;

#define __user
#define __iomem
#define likely(x)	(x)
#define unlikely(x)	(x)
#define EXPORT_SYMBOL(x)	extern int t32_kshim_export_##x
#define MODULE_PARM_DESC(a, b)	extern int t32_kshim_desc_##a
#define module_param_named(a, b, c, d)	extern int t32_kshim_param_##a
#define THIS_MODULE	((struct module *)0)

/* not faithful: parse only */
struct va_format {
	const char *fmt;
	va_list *va;
};
int printk(const char *fmt, ...);
bool capable(int cap);
void msleep(unsigned int msecs);
void mdelay(unsigned long msecs);

struct device_driver {
	const char *name;
	struct module *owner;
};
struct i2c_driver {
	struct device_driver driver;
	const unsigned short *address_list;
};
#define I2C_CLIENT_END	0xfffeU
int i2c_register_driver(struct module *owner, struct i2c_driver *drv);
void i2c_del_driver(struct i2c_driver *drv);
int i2c_transfer(struct i2c_adapter *adap, struct i2c_msg *msgs, int num);
void *i2c_get_clientdata(const struct i2c_client *client);
void i2c_set_clientdata(struct i2c_client *client, void *data);

/* clocks: Linux 4.4 include/linux/clk.h */
struct clk *clk_get(struct device *dev, const char *id);
struct clk *devm_clk_get(struct device *dev, const char *id);
void clk_put(struct clk *clk);
void devm_clk_put(struct device *dev, struct clk *clk);
int clk_prepare(struct clk *clk);
void clk_unprepare(struct clk *clk);
int clk_enable(struct clk *clk);
void clk_disable(struct clk *clk);
unsigned long clk_get_rate(struct clk *clk);
int clk_set_rate(struct clk *clk, unsigned long rate);

static inline int clk_prepare_enable(struct clk *clk)
{
	int ret;

	ret = clk_prepare(clk);
	if (ret)
		return ret;
	ret = clk_enable(clk);
	if (ret)
		clk_unprepare(clk);
	return ret;
}

static inline void clk_disable_unprepare(struct clk *clk)
{
	clk_disable(clk);
	clk_unprepare(clk);
}

/* gpio: Linux 4.4 include/asm-generic/gpio.h */
#define ARCH_NR_GPIOS	512
int gpio_request(unsigned int gpio, const char *label);
void gpio_free(unsigned int gpio);
struct gpio_desc *gpio_to_desc(unsigned int gpio);
int gpiod_direction_input(struct gpio_desc *desc);
int gpiod_direction_output_raw(struct gpio_desc *desc, int value);
int gpiod_set_debounce(struct gpio_desc *desc, unsigned int debounce);

static inline bool gpio_is_valid(int number)
{
	return number >= 0 && number < ARCH_NR_GPIOS;
}

static inline int gpio_direction_input(unsigned int gpio)
{
	return gpiod_direction_input(gpio_to_desc(gpio));
}

static inline int gpio_direction_output(unsigned int gpio, int value)
{
	return gpiod_direction_output_raw(gpio_to_desc(gpio), value);
}

static inline int gpio_set_debounce(unsigned int gpio, unsigned int debounce)
{
	return gpiod_set_debounce(gpio_to_desc(gpio), debounce);
}

#endif
