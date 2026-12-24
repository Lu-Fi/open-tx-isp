/* openimp #1956 (TV-1): T10/T20 apical_isp_contrast_s_control (real text, FN_FILE): with all ten contrast
 * nodes used and the gain above the last node the value comes from the last node, not from the bytes behind
 * the array. */
#include <stdio.h>
#include <string.h>

#define ISP_SUCCESS 0
#define CONTRAST_CURVES_MAXNUM 10
#define V4L2_MBUS_FMT_YUYV8_1X16 0x2011
#define ISP_CORE_RUNING_MODE_DAY_MODE 0
#define TX_ISP_PRIV_PARAM_DAY_MODE 0
#define TX_ISP_PRIV_PARAM_NIGHT_MODE 1
#define TSCENE_MODES 1
#define COMMAND_SET 1
#define CONTRAST_STRENGTH_ID 7
struct v4l2_control { int id, value; };
struct v4l2_ctrl { int val; };
struct v4l2_mbus_framefmt { unsigned int code; };
struct video_device { void *drv; };
typedef struct { struct { struct v4l2_ctrl *contrast; int daynight; } ctrls; } image_tuning_vdrv_t;
typedef struct { struct { unsigned char contrast[CONTRAST_CURVES_MAXNUM][2]; unsigned char behind[2]; } customer[2]; } TXispPrivParamManage;
typedef struct { int type, dir, id, value; } apical_api_control_t;
struct tx_isp_core_device { struct video_device *tun; TXispPrivParamManage *param; struct { struct v4l2_mbus_framefmt mbus; } vin; };
static struct { unsigned int global_sensor_analog_gain, global_sensor_digital_gain, global_isp_digital_gain; } stab;
static unsigned int gain_x32;
static unsigned int math_exp2(unsigned int v, int a, int b) { (void)v; (void)a; (void)b; return gain_x32; }
static void *video_get_drvdata(struct video_device *v) { return v->drv; }
static int cmd_value = -1;
static unsigned char apical_command(int t, int i, int v, int d, int *r) { (void)t; (void)i; (void)d; (void)r; cmd_value = v; return 0; }
#define inline
#include FN_FILE

static unsigned int node(unsigned int value, unsigned int y) { return value < 128 ? value * y / 128 : y + (0xff - y) * (value - 128) / 128; }

int main(void)
{
	static struct v4l2_ctrl con;
	static image_tuning_vdrv_t tun = { { &con, ISP_CORE_RUNING_MODE_DAY_MODE } };
	static struct video_device vd = { &tun };
	static TXispPrivParamManage par;
	static struct tx_isp_core_device core = { &vd, &par };
	struct v4l2_control c = { 0, 0 };
	static const unsigned char behind[][2] = { { 0x00, 0x77 }, { 0x40, 0x10 }, { 0x09, 0xf0 }, { 0xff, 0x00 }, { 0x0a, 0x01 } };
	unsigned int i, k, v, bad = 0;

	for (i = 0; i < CONTRAST_CURVES_MAXNUM; i++) { par.customer[0].contrast[i][0] = i + 1; par.customer[0].contrast[i][1] = 100 + 10 * i; }
	for (k = 0; k < sizeof(behind) / sizeof(behind[0]); k++) {
		memcpy(par.customer[0].behind, behind[k], 2);
		for (v = 0; v < 256; v += 5) {
			con.val = v;
			gain_x32 = (10 << 5) + 1 + 77 * k;		/* above the last node (10 << 5) */
			cmd_value = -1;
			apical_isp_contrast_s_control(&core, &c);
			if (cmd_value != (int)node(v, 190) && bad++ < 5)
				printf("FAIL: gain above the last node, bytes behind %02x %02x, contrast %u: value %d, want %u (last node)\n", behind[k][0], behind[k][1], v, cmd_value, node(v, 190));
			gain_x32 = (4 << 5) + 16;			/* between node 4 and 5: unchanged interpolation */
			apical_isp_contrast_s_control(&core, &c);
			{
				unsigned int v1 = node(v, 130), v2 = node(v, 140), x1 = 4 << 5, x2 = 5 << 5;
				unsigned int want = ((gain_x32 - x1) * v2 + (x2 - gain_x32) * v1) / (x2 - x1);
				if (cmd_value != (int)want && bad++ < 5) printf("FAIL: between nodes: value %d, want %u\n", cmd_value, want);
			}
		}
	}
	/* seven nodes used, 0xff terminator: last used node, as before */
	par.customer[0].contrast[7][0] = 0xff;
	con.val = 200; gain_x32 = 20 << 5; apical_isp_contrast_s_control(&core, &c);
	if (cmd_value != (int)node(200, 160)) { printf("FAIL: terminated curve: value %d, want %u\n", cmd_value, node(200, 160)); bad++; }
	if (!bad) printf("t20_contrast_last_node_1956: ok\n");
	return bad != 0;
}
