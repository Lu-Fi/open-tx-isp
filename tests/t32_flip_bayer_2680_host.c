/*
 * Host run of the Bayer order after a sensor flip, T32 and T33 (openimp #2680).  check_t32_flip_bayer_2680.sh pastes the
 * driver bodies in (FLIP_BODIES).  Reads cases "old code change" (hex) and prints per case the value of the order
 * register (T33: word 8 of list 33) after the hold ended, the flag, the number of messages and of list starts.
 */
#include <stdio.h>
typedef unsigned int u32;
typedef unsigned char u8;
#define ACCESS_ONCE(x) (x)
#define spin_lock_irqsave(l, f) ((void)(l), (f) = 0)
#define spin_unlock_irqrestore(l, f) ((void)(l), (void)(f))
#define T32_MBUS_SBGGR8 0x5200U
#define T33_MOD_TOP 33
static int t33_flip_lock, t33_vic_hold;
static u32 t32_flip_vic_rel = 0x4440, reg78, msgs, trigs, bad, vic;
static struct { u32 releases; } t33_flip_st;
static u8 ipcCfgMode = 1;
static u32 t33_st_isp_init_par_mode[1008];
static void t32_vic_wr(u32 v, u32 off, u32 val) { (void)v; (void)off; (void)val; vic++; }
#define isp_printf(...) (msgs++)
static u32 isp_rd(u32 off) { bad += off != 0x78; return reg78; }
static void isp_wr(u32 off, u32 v) { bad += off != 0x78; reg78 = v; }
static u32 tisp_reg_read_t33(u32 ch, u32 mod, u32 reg) { bad += ch || mod != 33 || reg != 8; return reg78; }
static int tisp_reg_write_t33(u32 ch, u32 mod, u32 reg, u32 v) { bad += ch || mod != 33 || reg != 8; reg78 = v; return 0; }
static int tisp_rcfg_module_cfg_trig(u32 ch, u32 mod) { bad += ch || mod != 33; trigs++; return 0; }
FLIP_BODIES
int main(void)
{
	u32 old, code, change;

	t33_st_isp_init_par_mode[226] = 1;
	while (scanf("%x %x %x", &old, &code, &change) == 3) {
		reg78 = old; msgs = trigs = bad = vic = 0;
		t33_vic_hold = 2;
		t32_hw_bayer_sync(code, change);
		t33_vic_hold_tick(0x10);
		if (reg78 != old || msgs || vic)
			bad++;				/* before the VICs run again */
		t33_vic_hold_tick(0x10);
		printf("%x %x %x %x %x\n", reg78, t32_bayer_change, msgs, trigs, bad);
	}
	return 0;
}
