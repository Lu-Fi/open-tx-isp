/* T30 apical_isp_core_ops_s_ctrl EXPR_ATTR (0x8000025), vendor tx-isp-t30.ko 0x7f04..0x8004 (openimp #1537).
 * Included once from tx_isp_t30_recovered.c; the host guard tests/check_t30_s_ctrl_expr_1537.sh includes it with stubs. */
#ifndef TX_ISP_T30_S_CTRL_EXPR_H
#define TX_ISP_T30_S_CTRL_EXPR_H

/* user struct, 12 bytes as in the vendor (sp+24: lw 24 / lw 28 / lhu 32) */
struct t30_s_ctrl_expr {
	uint32_t mode;		/* 0 = auto, else manual integration time */
	uint32_t unit;		/* 1 = microseconds */
	uint16_t time;
};

/* attr = sensor attributes (core dev_priv +0x120); its u16 at +0x80 is one_line_expr_in_us */
static int32_t t30_s_ctrl_expr(void *attr, uintptr_t uptr)
{
	struct t30_s_ctrl_expr e = { 0, 0, 0 };
	uint32_t reason = 0;
	uint32_t it;
	uint16_t line_us;

	if ((((uint32_t)(uptr + sizeof(e)) | (uint32_t)uptr) & (uint32_t)T30_GP_ADDR_LIMIT()) == 0) {
		__might_sleep("include/linux/kernel.h", 0xc9, 0);
		copy_from_user(&e, (const void __user *)uptr, sizeof(e));
	}
	/* beyond vendor (BEYOND_VENDOR.md, openimp #1446, user OK 2026-12-14): unit != 1 sends the
	 * time unchanged, the vendor sends 0 */
	it = e.time;
	if (e.unit == 1 && e.mode != 0) {
		line_us = *(uint16_t *)((char *)attr + 0x80);
		if (line_us == 0) {
			printk("err: %s,%d one_line_expr_in_us = %d \n", "apical_isp_expr_s_ctrl", 0x8ec, 0);
			return -1;
		}
		it = e.time / line_us;
	}
	if (apical_command(1, 0xf, e.mode != 0, 0, &reason) != 0) {
		printk("err: %s,%d apical_command err \n", "apical_isp_expr_s_ctrl", 0x8f7);
		return -1;
	}
	if (e.mode == 0)
		return 0;
	if (apical_command(1, 0x22, it, 0, &reason) == 0)
		return 0;
	printk("err: %s,%d apical_command err \n", "apical_isp_expr_s_ctrl", 0x902);
	return -1;
}

#endif
