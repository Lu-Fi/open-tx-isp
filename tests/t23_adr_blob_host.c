/* openimp #539 (worker Z6): host harness for rewritten T23 ADR OEM-layer functions (driver/t23/tx_isp_t23_adr_oem.inc,
 * cut out by t23_adr_blob_check.sh into t23_adr_blob.inc).  Generates the states of
 * tools/ko_emu/oracle_t23_adr_blob.py (same xorshift32 stream: both OEM blobs filled word by word, the function's
 * control words 0 / 1 / random), runs the function with system_reg_write recorded and prints the crc32 of the
 * canonical result text per state (oracle txt(); a third argument prints the text).
 * argv[1] = function, argv[2] = number of states. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <zlib.h>
#define noinline __attribute__((noinline))
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define DSZ 28064
#define BSZ 19216
/* the OEM layer keeps pointers in 32-bit words (MIPS32): the blobs live below 2 GB (MAP_32BIT) */
static uint8_t *oemd_blob_data_2c120, *oemd_blob_bss_10a30;
#include "../driver/t23/tx_isp_t23_adr_syms.inc"	/* oemd_<vendor symbol> accessors into the two blobs */
static uint32_t regw[4096][2], nregw;
static int32_t system_reg_write(uint32_t a, uint32_t v)
{
	if (nregw < 4096) { regw[nregw][0] = a; regw[nregw][1] = v; }
	nregw++;
	return 0;
}
#include "t23_adr_blob.inc"

static uint32_t X;
static uint32_t nx(void) { X ^= X << 13; X ^= X >> 17; X ^= X << 5; return X; }
static uint32_t word(void)
{
	static const uint32_t sp[5] = { 0, 1, 0xffffffffu, 0x80000000u, 0 };
	uint32_t x = nx(), k;

	if ((x & 15) < 13) return nx();
	k = (x >> 4) % 5;
	return k == 4 ? (nx() & 0xff) : sp[k];
}
static char tb[1 << 20];
static size_t tl;
#define P(...) (tl += snprintf(tb + tl, sizeof(tb) - tl, __VA_ARGS__))
static void dump(char c, const uint8_t *blob, const uint32_t *in, uint32_t n)
{
	uint32_t i, w, db = (uint32_t)(uintptr_t)oemd_blob_data_2c120, bb = (uint32_t)(uintptr_t)oemd_blob_bss_10a30;

	for (i = 0; i < n / 4; i++) {
		memcpy(&w, blob + 4 * i, 4);
		if (w == in[i]) continue;
		if (w - db < DSZ) P("%c%x=pd%x;", c, 4 * i, w - db);
		else if (w - bb < BSZ) P("%c%x=pb%x;", c, 4 * i, w - bb);
		else P("%c%x=%x;", c, 4 * i, w);
	}
}
int main(int argc, char **argv)
{
	static uint32_t ind[DSZ / 4], inb[BSZ / 4];
	int n, nst = argc > 2 ? atoi(argv[2]) : 2000;
	uint32_t i, ctl_off;
	uint64_t (*fn)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);

	/* pointer words (blob 'd'/'b', offset) -> targets as in oracle FUNCS: state n, pointer k -> (n + k) % 2 */
	static const struct { char r; uint32_t off; char tr[2]; uint32_t toff[2]; } dpi_ptr[2] = {
		{ 'd', 0x2f8b0 - 0x2c120, { 'd', 'b' }, { 0x32cbc - 0x2c120, 0x154d0 - 0x10a30 } },
		{ 'd', 0x2f8b4 - 0x2c120, { 'd', 'b' }, { 0x32d60 - 0x2c120, 0x13f00 - 0x10a30 } },
	};
	uint32_t nptr = 0, k;
	int has_ctl = 0;

	/* fixed address: dump() classifies written words by the blob address, so an ASLR-random MAP_32BIT base made a
	 * random written word fall into the blob range now and then (~7 % of runs failed one state; tools/lab/LESSONS.md) */
	oemd_blob_data_2c120 = mmap((void *)0x40000000UL, DSZ + BSZ, PROT_READ | PROT_WRITE,
				    MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
	if (oemd_blob_data_2c120 != (void *)0x40000000UL) { perror("mmap 0x40000000"); return 2; }
	oemd_blob_bss_10a30 = oemd_blob_data_2c120 + DSZ;
	if (argc > 1 && !strcmp(argv[1], "tiziano_adr_params_init")) { fn = LD_tiziano_adr_params_init; ctl_off = 0x13e90 - 0x10a30; has_ctl = 1; }
	else if (argc > 1 && !strcmp(argv[1], "tiziano_defog_params_init")) { fn = LD_tiziano_defog_params_init; ctl_off = 0; nptr = 2; }
	else { fprintf(stderr, "function?\n"); return 2; }
	X = 539;
	for (n = 0; n < nst; n++) {
		uint64_t v0;

		for (i = 0; i < DSZ / 4; i++) ind[i] = word();
		for (i = 0; i < BSZ / 4; i++) inb[i] = word();
		if (has_ctl) inb[ctl_off / 4] = n % 3 == 0 ? 0 : n % 3 == 1 ? 1 : nx();
		for (k = 0; k < nptr; k++) {
			uint32_t t = (n + k) % 2, a = (uint32_t)(uintptr_t)(dpi_ptr[k].tr[t] == 'd' ? oemd_blob_data_2c120 : oemd_blob_bss_10a30) + dpi_ptr[k].toff[t];

			if (dpi_ptr[k].r == 'd') ind[dpi_ptr[k].off / 4] = a; else inb[dpi_ptr[k].off / 4] = a;
		}
		memcpy(oemd_blob_data_2c120, ind, DSZ); memcpy(oemd_blob_bss_10a30, inb, BSZ);
		nregw = 0; tl = 0;
		v0 = fn(0, 0, 0, 0, 0);
		for (i = 0; i < nregw && i < 4096; i++) P("r%x=%x;", regw[i][0], regw[i][1]);
		dump('d', oemd_blob_data_2c120, ind, DSZ); dump('b', oemd_blob_bss_10a30, inb, BSZ);
		P("v%x", (uint32_t)v0);
		if (argc > 3) printf("%s\n", tb); else printf("%08lx\n", crc32(0, (const unsigned char *)tb, tl));
	}
	return 0;
}
