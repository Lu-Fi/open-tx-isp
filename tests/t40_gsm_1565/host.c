/*
 * t40_gsm_1565 host guard (openimp #1565): the T40 GSM histogram functions of driver/t40/tx_isp_t40_recovered.c
 * (extracted by t40_gsm_1565.sh into t40_gsm.c, with fix_point_mult2 / fix_point_div) on the cases of
 * tools/gen_t40_gsm_1565.py, compared with the frozen stock hashes in expected.txt.
 * Log encoding (32-bit words, FNV-1a): read 1,reg  write 2,reg,val  push 3,chn,event  set_cb 4,chn,event,fn
 * irq_func_set 5,idx,fn  lock_init 6,lock  lock 7,lock  unlock 8,lock   (fn: main_process 1, sec_process 2,
 * interrupt_hist 3; lock: main 1, sec 2).
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef uint64_t u64;
static u64 div64_u64(u64 n, u64 d) { return d ? n / d : 0; }

static uintptr_t pstMainGsmOri, pstSecGsmOri;
static uint32_t stMainGsmInterOri[256], stSecGsmInterOri[256];
static int32_t main_gsm_slock_hist, sec_gsm_slock_hist;
static unsigned char __attribute__((aligned(4))) tisp_par_info[480];
static unsigned char __attribute__((aligned(4))) tisp_gsm_main_hist[1052], tisp_gsm_sec_hist[1052];
static unsigned char __attribute__((aligned(4))) tisp_gsm_main_hist_last[1052], tisp_gsm_sec_hist_last[1052];

int32_t tisp_gsm_interrupt_hist(void);
int32_t tisp_gsm_main_process(void);
int32_t tisp_gsm_sec_process(void);
int32_t tisp_gsm_single_get_hist(uintptr_t *ori);
int32_t tisp_gsm_dual_get_hist(uintptr_t *ori, uint32_t sec);
int32_t tisp_gsm_main_long_process_api(uintptr_t *ori);
int32_t tisp_gsm_sec_long_process_api(uintptr_t *ori);
int64_t fix_point_mult2(int32_t shift, int32_t pad, int32_t x_lo, int32_t x_hi, int32_t y_lo, int32_t y_hi);
int64_t fix_point_div(int32_t shift, int32_t pad, int32_t num_lo, int32_t num_hi, int32_t den_lo, int32_t den_hi);

static uint32_t h;
static void hb(const void *p, size_t n)
{
	const unsigned char *c = p;

	while (n--)
		h = (h ^ *c++) * 0x01000193U;
}
static void hw(uint32_t v) { hb(&v, 4); }

static uint32_t rd_main, rd_sec, ram_a[256], ram_b[256];
static int ia, ib;

static uint32_t fid(int32_t f)
{
	if (f == (int32_t)(uintptr_t)tisp_gsm_main_process) return 1;
	if (f == (int32_t)(uintptr_t)tisp_gsm_sec_process) return 2;
	if (f == (int32_t)(uintptr_t)tisp_gsm_interrupt_hist) return 3;
	return 0xff;
}
static uint32_t lid(uint32_t l)
{
	if (l == (uint32_t)(uintptr_t)&main_gsm_slock_hist) return 1;
	if (l == (uint32_t)(uintptr_t)&sec_gsm_slock_hist) return 2;
	return 0xff;
}

int32_t system_reg_read(uint32_t reg)
{
	hw(1); hw(reg);
	if (reg == 0x1b004) return (int32_t)rd_main;
	if (reg == 0x1b044) return (int32_t)rd_sec;
	if (reg == 0x501a8) return ia < 256 ? (int32_t)ram_a[ia++] : 0;
	if (reg == 0x501b8) return ib < 256 ? (int32_t)ram_b[ib++] : 0;
	return 0;
}
int32_t system_reg_write(uint32_t reg, uint32_t value) { hw(2); hw(reg); hw(value); return 0; }
int64_t tisp_event_push(uint32_t chn, uintptr_t ev) { hw(3); hw(chn); hw(((uint32_t *)ev)[2]); return 0; }
int32_t tisp_event_set_cb(int32_t chn, int32_t event, int32_t cb) { hw(4); hw(chn); hw(event); hw(fid(cb)); return 0; }
int32_t system_irq_func_set(int32_t index, int32_t handler) { hw(5); hw(index); hw(fid(handler)); return 0; }
int32_t private_spin_lock_init(int32_t *lock) { hw(6); hw(lid((uint32_t)(uintptr_t)lock)); return 0; }
int32_t __private_spin_lock_irqsave(uint32_t lock, uintptr_t flags) { (void)flags; hw(7); hw(lid(lock)); return 0; }
int private_spin_unlock_irqrestore(uintptr_t lock, uintptr_t flags) { (void)flags; hw(8); hw(lid((uint32_t)lock)); return 0; }

#include "t40_gsm.c"

static uint32_t x;
static uint32_t xn(void) { x ^= x << 13; x ^= x >> 17; x ^= x << 5; return x; }
static uint32_t ready(void) { return (xn() % 4) ? 1 : xn() % 3; }

int main(int argc, char **argv)
{
	unsigned char *tab[4] = { tisp_gsm_main_hist, tisp_gsm_sec_hist, tisp_gsm_main_hist_last, tisp_gsm_sec_hist_last };
	uint32_t *ori[2] = { stMainGsmInterOri, stSecGsmInterOri };
	uint32_t ramsa[256], ramsb[256], seed, want, par;
	char tag[16];
	FILE *f;
	int n = 0, bad = 0, i, j, t;

	if (argc < 2 || !(f = fopen(argv[1], "r"))) { fprintf(stderr, "usage: host expected.txt\n"); return 2; }
	if (fscanf(f, "%15s %x", tag, &want) != 2 || strcmp(tag, "init")) { fprintf(stderr, "t40_gsm_1565: bad expected\n"); return 2; }
	h = 0x811c9dc5U;
	tisp_gsm_main_init(); tisp_gsm_sec_init();
	hw(pstMainGsmOri == (uintptr_t)stMainGsmInterOri); hw(pstSecGsmOri == (uintptr_t)stSecGsmInterOri);
	if (h != want) { printf("t40_gsm_1565: init mismatch %08x / %08x\n", h, want); bad++; }
	while (fscanf(f, "%x %x", &seed, &want) == 2) {
		x = seed ? seed : 1;
		t = xn() % 4; par = t < 3 ? (uint32_t)t : xn();
		rd_main = ready(); rd_sec = ready();
		for (i = 0; i < 256; i++) ramsa[i] = xn();
		for (i = 0; i < 256; i++) ramsb[i] = xn();
		for (j = 0; j < 2; j++) {
			int kind = xn() % 4;

			for (i = 0; i < 256; i++) {
				uint32_t r;

				if (!kind) { ori[j][i] = 0; continue; }
				r = xn();
				ori[j][i] = kind == 1 ? (r & 0xff) : kind == 2 ? r : (r & 0x3fffff);
			}
		}
		for (j = 0; j < 4; j++) {
			int kind;

			for (i = 0; i < 0x41c; i++) tab[j][i] = xn() & 0xff;
			kind = xn() % 3;
			if (kind == 0) { tab[j][0x414] = 0x0d; tab[j][0x415] = 0x40; tab[j][0x416] = 0x90; tab[j][0x417] = 0xc0; }
			else if (kind == 1) { for (i = 0; i < 4; i++) tab[j][0x414 + i] = xn() & 0xff; }
			else {
				uint32_t v = xn() & 0xff;

				for (i = 0; i < 4; i++) { tab[j][0x414 + i] = v; v += xn() % 64; if (v > 255) v = 255; }
			}
		}
		memcpy(tisp_par_info + 456, &par, 4);
		h = 0x811c9dc5U;
		memcpy(ram_a, ramsa, sizeof(ram_a)); memcpy(ram_b, ramsb, sizeof(ram_b)); ia = ib = 0;
		hw(tisp_gsm_interrupt_hist());
		hb(stMainGsmInterOri, 1024); hb(stSecGsmInterOri, 1024);
		hw(tisp_gsm_main_long_process_api(&pstMainGsmOri));
		hb(tisp_gsm_main_hist, 0x41c); hb(tisp_gsm_main_hist_last, 0x41c);
		hw(tisp_gsm_sec_long_process_api(&pstSecGsmOri));
		hb(tisp_gsm_sec_hist, 0x41c); hb(tisp_gsm_sec_hist_last, 0x41c);
		memcpy(ram_a, ramsa, sizeof(ram_a)); memcpy(ram_b, ramsb, sizeof(ram_b)); ia = ib = 0;
		hw(tisp_gsm_dual_get_hist(&pstSecGsmOri, 1));
		hb(stSecGsmInterOri, 1024);
		if (h != want) { if (bad < 5) printf("t40_gsm_1565: case %08x: %08x / stock %08x\n", seed, h, want); bad++; }
		n++;
	}
	fclose(f);
	if (n < 100) { printf("t40_gsm_1565: only %d cases\n", n); return 1; }
	printf("t40_gsm_1565: %d cases, %d mismatches\n", n, bad);
	return bad ? 1 : 0;
}
