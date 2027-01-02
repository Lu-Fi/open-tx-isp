/* Apical firmware of the T10 / T20 ISP, read from the stock tx-isp-t20.ko (3.10.14); see int.h. */
/* Apical firmware of the T10 / T20: lens shading */
#include "int.h"

/* WHOLE_DRIVER_CANDIDATE fn_00000000000202e0 origin=model_output original=mesh_shading_modulate_strength */
int32_t mesh_shading_modulate_strength(int32_t *fsm_ptr)
{
    struct t20_isp_ctx *isp = t20_hdr(fsm_ptr)->isp;
    int32_t sum = t20_ae_gain_log2(isp);
    int32_t entry = _GET_MOD_ENTRY16_PTR(0xca);
    int32_t rows = _GET_ROWS(0xca);
    int32_t val = (sum >> 8) & 0xffff;
    int32_t mod = calc_modulation_u16(val, entry, rows);
    int32_t cur = APICAL_READ_32(0x39c) & 0xffff0000;
    return APICAL_WRITE_32(0x39c, cur | mod);
}
/*
 * Orientation of the LSC mesh as last written by shading_mesh_reload():
 * the reload mirrors the table columns unless the ISP mirror block is
 * bypassed (top 0x40 bit 1), so it follows the ISP hflip at reload time
 * (mode/WDR switch), like the vendor firmware.  -1 = never loaded.
 * Read-only state for /proc/jz/isp/isp-m0.
 */
static int t20_mesh_mirrored = -1;
static int t20_mesh_mode = -1;

int t20_mesh_state(int *mode)
{
	*mode = t20_mesh_mode;
	return t20_mesh_mirrored;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000207d4 origin=model_output original=shading_mesh_reload */
/*
 * Load the lens-shading mesh: three 32x32 pages (R, G, B), each node a
 * 32-bit word with the four alpha banks taken from the A / TL84 / D65
 * calibration tables.  The columns are mirrored when the ISP mirror
 * block is active (top 0x40 bit 1 clear), matching the sensor readout.
 */
int32_t shading_mesh_reload(int32_t mesh_mode)
{
	uint32_t table_addr[12];
	uint32_t *tables;
	uint32_t page;
	uint32_t row;
	uint32_t column;
	uint32_t node;
	uint32_t src_column;
	uint32_t mirror_bypassed;
	uint32_t top_ctrl;

	t20fw_trace("T20FW mesh_reload enter mode=%d\n", mesh_mode);
	memset(table_addr, 0, sizeof(table_addr));

	top_ctrl = APICAL_READ_32(0x40);
	mirror_bypassed = (top_ctrl & 2) ? 1 : 0;
	t20_mesh_mirrored = mirror_bypassed ? 0 : 1;
	t20_mesh_mode = mesh_mode;
	APICAL_WRITE_32(0x40, APICAL_READ_32(0x40) & 0xffffbfff); /* clear mesh bypass */
	/* Pages R=0, G=1, B=2; 32x32 nodes; mesh scale 1. */
	APICAL_WRITE_32(0x380, APICAL_READ_32(0x380) & 0xfffffcff);
	APICAL_WRITE_32(0x380, (APICAL_READ_32(0x380) & 0xfffff3ff) | 0x400);
	APICAL_WRITE_32(0x380, (APICAL_READ_32(0x380) & 0xffffcfff) | 0x2000);
	APICAL_WRITE_32(0x380, (APICAL_READ_32(0x380) & 0xffc0ffff) | 0x1f0000);
	APICAL_WRITE_32(0x380, (APICAL_READ_32(0x380) & 0xc0ffffff) | 0x1f000000);
	APICAL_WRITE_32(0x380, (APICAL_READ_32(0x380) & 0xffffffe3) | 4);
	APICAL_WRITE_32(0x390, (APICAL_READ_32(0x390) & 0xfffffffc) | 2); /* 4 alpha banks */

	/*
	 * Calibration IDs of the 3x3 R/G/B shading tables
	 * (apical_calibrations_id.h); D65 supplies the fourth alpha bank.
	 */
	table_addr[0] = (uint32_t)_GET_UCHAR_PTR(_GET_HDR_TABLE_INDEX(0x9c, mesh_mode));
	table_addr[1] = (uint32_t)_GET_UCHAR_PTR(_GET_HDR_TABLE_INDEX(0xa1, mesh_mode));
	table_addr[2] = (uint32_t)_GET_UCHAR_PTR(_GET_HDR_TABLE_INDEX(0xa6, mesh_mode));
	table_addr[3] = (uint32_t)_GET_UCHAR_PTR(_GET_HDR_TABLE_INDEX(0xab, mesh_mode));
	table_addr[4] = (uint32_t)_GET_UCHAR_PTR(_GET_HDR_TABLE_INDEX(0xb0, mesh_mode));
	table_addr[5] = (uint32_t)_GET_UCHAR_PTR(_GET_HDR_TABLE_INDEX(0xb5, mesh_mode));
	table_addr[6] = (uint32_t)_GET_UCHAR_PTR(_GET_HDR_TABLE_INDEX(0xba, mesh_mode));
	table_addr[7] = (uint32_t)_GET_UCHAR_PTR(_GET_HDR_TABLE_INDEX(0xbf, mesh_mode));
	table_addr[8] = (uint32_t)_GET_UCHAR_PTR(_GET_HDR_TABLE_INDEX(0xc4, mesh_mode));
	table_addr[9] = (uint32_t)_GET_UCHAR_PTR(_GET_HDR_TABLE_INDEX(0xba, mesh_mode));
	table_addr[10] = (uint32_t)_GET_UCHAR_PTR(_GET_HDR_TABLE_INDEX(0xbf, mesh_mode));
	table_addr[11] = (uint32_t)_GET_UCHAR_PTR(_GET_HDR_TABLE_INDEX(0xc4, mesh_mode));
	t20fw_trace("T20FW mesh_reload tables done p0=%p p11=%p\n",
	       (void *)(uintptr_t)table_addr[0], (void *)(uintptr_t)table_addr[11]);

	tables = table_addr;

	for (page = 0; (uintptr_t)page != 0xc00; page += 0x400) {
		for (row = 0; row != 0x400; row += 0x20) {
			for (column = 0; column != 0x20; column++) {
				src_column = 0x1f - column;
				if (mirror_bypassed != 0)
					src_column = column;
				node = (uint32_t)(*(uint8_t *)(tables[3] + column + row) << 8)
				     + (uint32_t)(*(uint8_t *)(tables[6] + column + row) << 0x10)
				     + (uint32_t)(*(uint8_t *)(tables[0] + column + row))
				     + (uint32_t)(*(uint8_t *)(tables[9] + column + row) << 0x18);
				/* Mesh memory lives at 0x4000, one word per node. */
				APICAL_WRITE_32(((row + (uintptr_t)page + src_column) << 2) + 0x4000, node);
			}
		}
		tables = &tables[1];
	}

	APICAL_WRITE_32(0x380, APICAL_READ_32(0x380) | 1);
	t20fw_trace("T20FW mesh_reload data done\n");
	return APICAL_WRITE_32(0x380, APICAL_READ_32(0x380) & 0xfffffffd);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000020b8c origin=model_output original=shading_mesh_load */
int32_t shading_mesh_load(int32_t mode)
{
	if (mode == 0 || mode == 3)
		mode = 0;
	return shading_mesh_reload(mode);
}
/*
 * Beyond vendor (T10/T20): lens-shading scale (IMP_ISP_Tuning_
 * SetMeshShadingScale, vendor libimp 3.12.0 0x62930).  The vendor function
 * writes the 3-bit "mesh scale" field of the mesh-shading register 0x380
 * (bits 2..4: reg = (reg & ~0x1c) | ((scale << 2) & 0x1c)) straight through
 * its userspace register mapping, returns 0, and -1 when tuning is not
 * enabled.  The public enum is 0..3 (L, M, H, U); the hardware field takes
 * 0..7 (default 1), larger values are refused here instead of being masked.
 *
 * The control validates the value and stores it; the write itself is done
 * at the frame-end interrupt (apical_isp_process_interrupt, bit 0), i.e.
 * between two frames, and only the 3-bit field is touched.  Like the vendor
 * register write it is lost when the firmware reloads its register sequence
 * (resolution or WDR switch): the application sends it again.
 * Device test pending (host harness: tests/t20_fw "lens-shading scale").
 */
static volatile uint32_t t20_mesh_scale_req;	/* bit 8 pending, bits 0..2 value */
static uint32_t t20_mesh_scale_cur = 0xff;	/* last value written, 0xff = none */
module_param(t20_mesh_scale_cur, uint, 0444);
MODULE_PARM_DESC(t20_mesh_scale_cur,
	"lens-shading scale last written by SetMeshShadingScale (255 = none)");

/* 0 on success, -EINVAL above 7 */
int t20_mesh_scale_request(uint32_t scale)
{
	if (scale > 7)
		return -EINVAL;
	t20_mesh_scale_req = 0x100 | scale;
	return 0;
}

T20_FW_FN void t20_mesh_scale_hw_apply(void)
{
	uint32_t req = t20_mesh_scale_req;
	uint32_t cur;

	if (!(req & 0x100))
		return;
	t20_mesh_scale_req = 0;
	cur = APICAL_READ_32(0x380);
	APICAL_WRITE_32(0x380, (cur & 0xffffffe3) | ((req & 7) << 2));
	t20_mesh_scale_cur = req & 7;
}
