/* SPDX-License-Identifier: GPL-2.0 */
/*
 * binary oracle, block "t32-privk": the clock and gpio wrappers of the vendor tx-isp-t32.ko (private_clk_get 0x94
 * .. private_clk_prepare_enable 0x248, private_gpio_request 0x17c .. private_gpio_set_debounce 0x5d0,
 * private_jzgpio_set_func) vs the exported wrappers of driver/t32/tx_isp_t32_funcs.c (openimp #539).
 * The driver file is kernel-only: it is compiled as it is against the kernel shim tests/t33_binoracle/kshim
 * (Linux 4.4 clock / gpio inlines), and the kernel functions the wrappers reach (clk_*, gpio_request / gpio_free,
 * gpio_to_desc, gpiod_*) are recorded calls on both sides.  The bo_ functions only fix the argument types.
 */
#include "tx_isp_t32_funcs.c"

u32 bo_private_clk_get(u32 dev, u32 id)
{
	return (u32)(uintptr_t)private_clk_get((struct device *)(uintptr_t)dev, (const char *)(uintptr_t)id);
}

u32 bo_private_devm_clk_get(u32 dev, u32 id)
{
	return (u32)(uintptr_t)private_devm_clk_get((struct device *)(uintptr_t)dev, (const char *)(uintptr_t)id);
}

void bo_private_clk_put(u32 clk)
{
	private_clk_put((struct clk *)(uintptr_t)clk);
}

void bo_private_devm_clk_put(u32 dev, u32 clk)
{
	private_devm_clk_put((struct device *)(uintptr_t)dev, (struct clk *)(uintptr_t)clk);
}

int bo_private_clk_prepare_enable(u32 clk)
{
	return private_clk_prepare_enable((struct clk *)(uintptr_t)clk);
}

void bo_private_clk_disable_unprepare(u32 clk)
{
	private_clk_disable_unprepare((struct clk *)(uintptr_t)clk);
}

u32 bo_private_clk_get_rate(u32 clk)
{
	return (u32)private_clk_get_rate((struct clk *)(uintptr_t)clk);
}

int bo_private_clk_set_rate(u32 clk, u32 rate)
{
	return private_clk_set_rate((struct clk *)(uintptr_t)clk, rate);
}

int bo_private_gpio_request(u32 gpio, u32 label)
{
	return private_gpio_request(gpio, (const char *)(uintptr_t)label);
}

void bo_private_gpio_free(u32 gpio)
{
	private_gpio_free(gpio);
}

int bo_private_gpio_direction_output(u32 gpio, u32 value)
{
	return private_gpio_direction_output(gpio, (int)value);
}

int bo_private_gpio_direction_input(u32 gpio)
{
	return private_gpio_direction_input(gpio);
}

int bo_private_gpio_set_debounce(u32 gpio, u32 debounce)
{
	return private_gpio_set_debounce(gpio, debounce);
}

int bo_private_jzgpio_set_func(u32 port, u32 func, u32 pins)
{
	return private_jzgpio_set_func((int)port, (int)func, pins);
}
