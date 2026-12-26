#!/bin/sh
# check_t40_exports_2131.sh [--mutate] [driver/t40]   (openimp #2131)
# T40: every symbol the stock tx-isp-t40.ko exports (__ksymtab of b311092b) is exported by ours, except the module init / exit functions
# tx_isp_init / tx_isp_exit (docs/BEYOND_VENDOR.md).
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); f=${1:-$H/../driver/t40}/tx_isp_t40_recovered.c
stock="fix_point_div_32 isp_printf private_capable private_clk_disable private_clk_disable_unprepare private_clk_enable private_clk_get
private_clk_get_rate private_clk_prepare_enable private_clk_put private_clk_set_rate private_devm_clk_get private_devm_clk_put
private_gpio_direction_output private_gpio_free private_gpio_request private_i2c_add_driver private_i2c_del_driver
private_i2c_get_clientdata private_i2c_set_clientdata private_i2c_transfer private_jzgpio_set_func private_msleep
tisp_log2_fixed_to_fixed tisp_math_exp2 tx_isp_subdev_deinit tx_isp_subdev_init"
check() {
	r=0; have=$(sed -n 's/^EXPORT_SYMBOL(\([a-z0-9_]*\));.*/\1/p')
	for s in $stock; do echo "$have" | grep -qx "$s" || { echo "check_t40_exports_2131: $s is not exported"; r=1; }; done
	return $r
}
[ "$(echo $stock | wc -w)" = 27 ] || { echo "check_t40_exports_2131: stock list damaged"; exit 1; }
check < "$f" || exit 1
if [ $mut = 1 ]; then
	for s in $stock; do
		sed "s/^EXPORT_SYMBOL($s);//" "$f" | check > /dev/null && { echo "check_t40_exports_2131: missing $s not seen"; exit 1; }
	done
fi
echo "check_t40_exports_2131: ok (27 stock exports)"
