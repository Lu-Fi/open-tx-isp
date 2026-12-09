/* Host test of the #1312 fixes in the lifted T41 code against the vendor tx-isp-t41.ko behaviour (disassembly
 * 2026-12-09): pm_suspend loops read the register BEFORE advancing (step 4, 8 bytes per register in the save area),
 * the api_get/get_at_list functions index their table by channel (blc: -1 when the block is missing), set_at_list
 * returns after the 15-entry loop, api_ae_set_weight copies to the second bank through &ae_info[channel].
 * Pointers live in the low 2 GB (MAP_32BIT) because the lifted code keeps them in uint32_t. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>

static uint32_t reg_log[256]; static unsigned nlog;
int32_t system_reg_read(int32_t a) { if (nlog < 256) reg_log[nlog++] = a; return (uint32_t)a * 2654435761u ^ 0x5a5a; }
static uint32_t ae_info[4], awb_info[4], blc_info[4], tisp_ae_api_cache[8], ae_cache[4];
static int t41_native_awb;
#define T41_AWB_CONVERGE 0
static int32_t t41_native_awb_control(uint32_t a, int b, void *c, int d, int e) { return 99; }

#include "t41_1312_fn.inc"

static void *low(size_t n) { void *p = mmap(0, n < 4096 ? 4096 : n, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0); assert(p != MAP_FAILED); return p; }
static uint32_t lo(void *p) { return (uint32_t)(uintptr_t)p; }
#define W32(b, off, v) (*(uint32_t *)((char *)(b) + (off)) = (v))
#define R32(b, off) (*(uint32_t *)((char *)(b) + (off)))

static struct { const char *n; int32_t (*f)(uint32_t, uintptr_t); uint32_t start, end; } pm[] = {
    {"ydns", tisp_ydns_pm_suspend, 0x10000, 0x1004c}, {"ae", tisp_ae_pm_suspend, 0x19004, 0x1907c},
    {"af", tisp_af_pm_suspend, 0x1a004, 0x1a124}, {"bcsh", tisp_bcsh_pm_suspend, 0x11000, 0x11074},
    {"clm", tisp_clm_pm_suspend, 0x12004, 0x1202c}, {"gsm", tisp_gsm_pm_suspend, 0x1b000, 0x1b034},
};

int main(void)
{
    unsigned i, k;
    /* pm_suspend: vendor loop (ko 0x57244 ydns, same shape in ae/af/bcsh/clm/gsm) */
    for (k = 0; k < 6; k++) {
        uint32_t *buf = low(4096), *cur = low(4096), n = (pm[k].end - pm[k].start) / 4;
        memset(buf, 0xee, 4096); *cur = lo(buf + 8);
        nlog = 0;
        assert(pm[k].f(0xdead, lo(cur)) == 0);
        assert(*cur == lo(buf + 8 + 2 * n));
        assert(nlog == n);
        for (i = 0; i < n; i++) {
            uint32_t r = pm[k].start + 4 * i;
            assert(reg_log[i] == r);                       /* register read at the stored address */
            assert(buf[8 + 2 * i] == r);
            assert(buf[8 + 2 * i + 1] == (r * 2654435761u ^ 0x5a5a));
        }
        assert(buf[8 + 2 * n] == 0xeeeeeeeeu && buf[7] == 0xeeeeeeeeu);   /* nothing beyond the range */
    }
    /* tisp_blc_api_get (ko 0x36e70): table by channel, -1 when missing */
    {
        uint16_t *out = low(4096); unsigned char *blk = low(4096);
        blk[73] = 0x41; *(uint16_t *)(blk + 20) = 1; *(uint16_t *)(blk + 22) = 2; *(uint16_t *)(blk + 24) = 3; *(uint16_t *)(blk + 26) = 4;
        blc_info[0] = 0; blc_info[1] = lo(blk);
        memset(out, 0x77, 64);
        assert(tisp_blc_api_get(0, lo(out)) == -1 && out[0] == 0x7777);
        assert(tisp_blc_api_get(1, lo(out)) == 0);
        assert(out[0] == 0x41 && out[1] == 1 && out[2] == 2 && out[3] == 3 && out[4] == 4);
    }
    /* tisp_awb_get_converge_step (ko 0x32b9c) */
    {
        unsigned char *p0 = low(4096), *q = low(4096); uint32_t *out = low(4096), *pp = low(4096);
        *(uint32_t *)p0 = lo(q); *(uint16_t *)(q + 3286) = 0x1234; W32(q, 12, 11); W32(q, 16, 22); W32(q, 20, 33); W32(q, 24, 44);
        awb_info[1] = lo(p0); t41_native_awb = 0; (void)pp;
        assert(tisp_awb_get_converge_step(1, lo(out)) == 0);
        assert(out[0] == 0x1234 && out[1] == 11 && out[2] == 22 && out[3] == 33 && out[4] == 44);
    }
    /* tisp_ae_get_at_list / set_at_list (ko 0x2ccb4 / 0x2cc20) */
    {
        unsigned char *p = low(8192), *cache = low(8192); uint32_t *base = low(4096), *out = low(4096), *in = low(4096);
        *(uint32_t *)p = lo((char *)base);               /* *p = base of the channel block */
        ae_info[1] = lo(p); ae_cache[1] = lo(cache);
        for (i = 0; i < 15; i++) *(uint16_t *)((char *)base + (928 + i) * 2 + 46) = 100 + i;
        memset(out, 0x55, 128);
        assert(tisp_ae_get_at_list(1, lo(out)) == 0);
        for (i = 0; i < 15; i++) assert(out[2 * i] == 100 + i && out[2 * i + 1] == 0);
        assert(out[30] == 0x55555555u);
        for (i = 0; i < 15; i++) { in[2 * i] = 7000 + i; in[2 * i + 1] = 0xabcd; }
        memset((char *)base + 1902, 0x11, 60); for (i = 0; i < 60; i++) cache[1600 + i] = i;
        assert(tisp_ae_set_at_list(1, 1, lo(in)) == 0);   /* a1==1: only the loop, then return */
        for (i = 0; i < 15; i++) assert(*(uint16_t *)((char *)base + (928 + i) * 2 + 46) == 7000 + i);
        assert(((unsigned char *)base)[1902 + 30] == 0x11 && ((unsigned char *)base)[1902 + 59] == 0x11);   /* no cache copy after the loop */
        assert(tisp_ae_set_at_list(1, 0, lo(in)) == 0);   /* else: 60 bytes from the cache block */
        for (i = 0; i < 60; i++) assert(((unsigned char *)base)[1902 + i] == i);
    }
    /* api_ae_set_weight (ko 0x2aa3c) */
    {
        unsigned char *b0 = low(32768), *b1 = low(32768), *in = low(4096), *p = low(4096);
        *(uint32_t *)p = lo(b0); *(uint32_t *)(p + 4) = lo(b1); ae_info[1] = lo(p);
        memset(tisp_ae_api_cache, 0, sizeof tisp_ae_api_cache);
        memset(in, 0, 4096); W32(in, 0, 1); W32(in, 4, 1);
        for (i = 0; i < 225; i++) { in[8 + i] = i % 9; in[233 + i] = 200 - i; }
        api_ae_set_weight(1, lo(in));
        assert(((unsigned char *)tisp_ae_api_cache)[2] == 1 && ((unsigned char *)tisp_ae_api_cache)[3] == 1);
        for (i = 0; i < 225; i++) {
            assert(b0[1262 + i] == in[8 + i]);                      /* first bank, plain copy */
            assert(b1[9512 + i] == (unsigned char)(8 - in[8 + i])); /* second bank via &ae_info[ch] (s3 base) */
            assert(b0[2094 + i] == in[233 + i]);
        }
    }
    puts("t41_lift_1312_host: OK");
    return 0;
}
