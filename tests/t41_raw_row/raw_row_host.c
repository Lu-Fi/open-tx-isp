/* Host harness for the T41 RAW row control (openimp #1385): runs
 * tisp_s_raw_row_control -> tisp_raw_set_row_control (cut from
 * driver/t41/tx_isp_t41_recovered.c into raw_row.inc by
 * tests/check_t41_raw_row_1385.sh) with logging stubs.
 * stdin (one case per line): channel rp1 rp2 rp3 par0 par1 par30 req0..req8
 * stdout per case: the call log (W reg val / S ms / C off / D|I 11 words /
 * P), then "R ret rp1 rp2 rp3". */
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define READ_ONCE(x) (x)
#define KERN_WARNING ""
static uint32_t rp_words[12];
#define T41_RAW_RP(i) (rp_words[i])
static unsigned char tisp_par_info_storage[504];
static unsigned int t41_raw_disable_ms = 1000;

static int t41_raw_ready(void) { return 0; }
static long t41_raw_wait(unsigned int off, unsigned int timeout_ms)
{
    (void)timeout_ms;
    printf("C %u\n", off);
    return 0;
}
static void system_reg_write(uint32_t reg, uint32_t val) { printf("W %#x %#x\n", reg, val); }
static void private_msleep(uint32_t ms) { printf("S %u\n", ms); }
static int isp_printf(uint32_t level, const char *fmt, ...) { (void)level; (void)fmt; printf("P\n"); return 0; }
static int printk(const char *fmt, ...) { (void)fmt; return 0; }
static void dma_log(char tag, uintptr_t w)
{
    const uint32_t *p = (const uint32_t *)w;
    int i;

    printf("%c", tag);
    for (i = 0; i < 11; i++)
        printf(" %#x", p[i]);
    printf("\n");
}
static int32_t tisp_ddr_to_isp_raw(uint32_t ch, uintptr_t w) { (void)ch; dma_log('D', w); return 0; }
static int32_t tisp_isp_to_ddr_raw(uint32_t ch, uintptr_t w) { (void)ch; dma_log('I', w); return 0; }
int64_t tisp_raw_set_row_control(uint32_t channel, uintptr_t ctrl_addr);

#include "raw_row.inc"

int main(void)
{
    uint32_t ch, req[9], par[3];
    uint32_t *pi = (uint32_t *)(void *)tisp_par_info_storage;

    while (scanf("%u %u %u %u %u %u %u", &ch, &rp_words[1], &rp_words[2], &rp_words[3],
                 &par[0], &par[1], &par[2]) == 7) {
        int i;

        for (i = 0; i < 9; i++)
            if (scanf("%u", &req[i]) != 1)
                return 2;
        pi[0] = par[0];
        pi[1] = par[1];
        pi[30] = par[2];
        i = tisp_s_raw_row_control(ch, (uintptr_t)req);
        printf("R %#x %u %u %u\n", (uint32_t)i, rp_words[1], rp_words[2], rp_words[3]);
        fflush(stdout);
    }
    return 0;
}
