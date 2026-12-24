// SPDX-License-Identifier: GPL-2.0
/*
 * T33 default bin path ioctls 0xc004542a / 0xc004542b: sel bound (Lu-Fi/openimp#1938).
 * driver/t32/tx_isp_t33_bin.h t33_bin_set_path / t33_bin_get_path on a 4096-byte table like
 * tx_isp_t32_core.c t33_bin_tab.  The ops check every table access against the table bounds instead of doing it.
 * In range (idx 0..3, sel 0..3): same slot address, return and replies as the vendor (tx-isp-t33.ko 0x15f90 /
 * 0x1606c).  idx >= 4: 0 without access (vendor).  sel >= 4: -EINVAL without any table access (beyond vendor;
 * the vendor writes / reads at tab + 1832 / 1840 + idx * 544 + sel * 136).
 * The table lives below 4 GiB (MAP_32BIT) because the context stores 32-bit pointers like on MIPS.
 */
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
typedef uint32_t u32;
typedef uint8_t u8;
#include "tx_isp_t33_bin.h"

#define TAB_BYTES 4096

static u8 *tab, *priv;
static u32 *ctx;
static int fails, oob, ncopy, nfmt, nctu;
static u8 *last_to;
static const u8 *last_fmt;

static int in_tab(const u8 *p, unsigned long n)
{
	return p >= tab && p + n <= tab + TAB_BYTES;
}

static int h_cfu(void *to, const void *from, unsigned long n) { memcpy(to, from, n); return 0; }
static int h_ctu(void *to, const void *from, unsigned long n) { nctu++; memcpy(to, from, n); return 0; }
static int h_sprintf(char *buf, const char *fmt, const char *arg)
{
	(void)arg;
	nfmt++;
	last_fmt = (const u8 *)fmt;
	if (!in_tab((const u8 *)fmt, 128)) {
		oob++;
		return 0;
	}
	return snprintf(buf, 128, "%.127s", fmt);
}
static void *h_memcpy(void *to, const void *from, unsigned long n)
{
	ncopy++;
	last_to = to;
	if (!in_tab(to, n)) {
		oob++;
		return to;
	}
	return memcpy(to, from, n);
}
static int h_printf(int level, const char *fmt, ...) { (void)level; (void)fmt; return 0; }

static const struct t33_bin_ops ops = { h_cfu, h_ctu, h_sprintf, h_memcpy, h_printf, NULL, NULL, NULL };

static void req_fill(u8 *r, u32 idx, u32 sel, const char *path)
{
	memset(r, 0, T33_BIN_REQ_BYTES);
	memcpy(r, &idx, 4);
	memcpy(r + 4, &sel, 4);
	if (path)
		snprintf((char *)r + 8, T33_BIN_REQ_BYTES - 8, "%s", path);
}

static void reset(void) { oob = ncopy = nfmt = nctu = 0; last_to = NULL; last_fmt = NULL; }

#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL: " __VA_ARGS__); printf("\n"); } } while (0)

int main(void)
{
	static const u32 bad_sel[] = { 4, 5, 15, 0x01e1e1e2U, 0x80000000U, 0xffffffffU };
	u8 *m = mmap(NULL, 2 * TAB_BYTES, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
	u8 r[T33_BIN_REQ_BYTES], snap[TAB_BYTES];
	u32 idx, sel, x;
	char path[64];
	int ret;

	if (m == MAP_FAILED) {
		printf("t33_bin_sel_host: mmap MAP_32BIT failed\n");
		return 1;
	}
	tab = m;
	priv = m + TAB_BYTES;
	ctx = (u32 *)(priv + 512);
	memset(tab, 0, TAB_BYTES);
	x = (u32)(uintptr_t)tab;
	memcpy(priv + 276, &x, 4);
	x = (u32)(uintptr_t)priv;
	memcpy(ctx, &x, 4);

	/* in range: vendor slot address, stored path read back */
	for (idx = 0; idx < 4; idx++)
		for (sel = 0; sel < 4; sel++) {
			snprintf(path, sizeof(path), "/etc/sensor/i%u-s%u.bin", idx, sel);
			req_fill(r, idx, sel, path);
			reset();
			ret = t33_bin_set_path((u8 *)ctx, r, &ops);
			CHECK(ret == 0 && ncopy == 1 && !oob && last_to == tab + 1832 + idx * 544 + sel * 136,
			      "set idx %u sel %u ret %d copies %d oob %d", idx, sel, ret, ncopy, oob);
		}
	for (idx = 0; idx < 4; idx++)
		for (sel = 0; sel < 4; sel++) {
			snprintf(path, sizeof(path), "/etc/sensor/i%u-s%u.bin", idx, sel);
			req_fill(r, idx, sel, NULL);
			reset();
			ret = t33_bin_get_path((u8 *)ctx, r, &ops);
			CHECK(ret == 0 && nfmt == 1 && nctu == 1 && !oob && last_fmt == tab + 1840 + idx * 544 + sel * 136 &&
			      !strcmp((char *)r + 8, path), "get idx %u sel %u ret %d reply '%s'", idx, sel, ret, (char *)r + 8);
		}

	/* idx out of range: 0 and no access (vendor) */
	memcpy(snap, tab, TAB_BYTES);
	for (idx = 4; idx < 9; idx += 3) {
		req_fill(r, idx, 0, "/x");
		reset();
		ret = t33_bin_set_path((u8 *)ctx, r, &ops);
		CHECK(ret == 0 && !ncopy, "set idx %u ret %d copies %d", idx, ret, ncopy);
		reset();
		ret = t33_bin_get_path((u8 *)ctx, r, &ops);
		CHECK(ret == 0 && !nfmt && !nctu, "get idx %u ret %d", idx, ret);
	}

	/* sel out of range: -EINVAL, no table access, no reply (beyond vendor) */
	for (idx = 0; idx < 4; idx++)
		for (x = 0; x < sizeof(bad_sel) / sizeof(bad_sel[0]); x++) {
			req_fill(r, idx, bad_sel[x], "/evil");
			reset();
			ret = t33_bin_set_path((u8 *)ctx, r, &ops);
			CHECK(ret == -22 && !ncopy && !oob, "set idx %u sel 0x%x ret %d copies %d oob %d", idx,
			      bad_sel[x], ret, ncopy, oob);
			reset();
			ret = t33_bin_get_path((u8 *)ctx, r, &ops);
			CHECK(ret == -22 && !nfmt && !nctu && !oob, "get idx %u sel 0x%x ret %d fmt %d oob %d", idx,
			      bad_sel[x], ret, nfmt, oob);
		}
	CHECK(!memcmp(snap, tab, TAB_BYTES), "table changed by rejected requests");

	printf("t33_bin_sel_host: %s (%d fails)\n", fails ? "FAIL" : "PASS", fails);
	return fails ? 1 : 0;
}
