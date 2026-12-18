/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T41 pipeline top (tiziano-tstp): register image of tisp_tstp_reg_cfg (openimp #1520).
 *
 * Hand translation of the stock tisp_tstp_reg_cfg (tx-isp-t41.ko md5 a7149dfe 0x63d00..0x6410c,
 * 132 instructions; same body as T40 #142 with the bank fixed to 0x60000).  The parameter block is
 * the 154-byte main_tstp buffer (.bss+17632, vmalloc'd and zeroed by tisp_tstp_init, filled by
 * tisp_tstp_param_array_set); it is read with unaligned little-endian words (lwl/lwr) and
 * halfwords.  31 writes in the stock order; the last one is the stock tail call.
 */
#ifndef TX_ISP_T41_TSTP_H
#define TX_ISP_T41_TSTP_H

#define T41_TSTP_PARAM_SIZE 154
#define T41_TSTP_NREGS      31
#define T41_TSTP_BASE       0x60000u

static inline uint32_t t41_tstp_h(const uint8_t *p, unsigned int o)
{
    return (uint32_t)p[o] | ((uint32_t)p[o + 1] << 8);
}

static inline uint32_t t41_tstp_w(const uint8_t *p, unsigned int o)
{
    return t41_tstp_h(p, o) | (t41_tstp_h(p, o + 2) << 16);
}

/* Fill reg[]/val[] (T41_TSTP_NREGS entries, stock order); returns the count. */
static inline unsigned int t41_tstp_regs(const uint8_t *p, uint32_t *reg, uint32_t *val)
{
    unsigned int n = 0, i;

#define T41_TSTP_PUT(off, v) do { reg[n] = T41_TSTP_BASE + (off); val[n] = (v); n++; } while (0)
    T41_TSTP_PUT(0, t41_tstp_w(p, 0));                                  /* 0x63d28 lwl 3 / lwr 0 */
    T41_TSTP_PUT(4, (t41_tstp_h(p, 4) & 0xf) | ((t41_tstp_h(p, 6) << 4) & 0xff) |
                    ((t41_tstp_h(p, 8) << 8) & 0xf00) | ((t41_tstp_h(p, 10) << 12) & 0x1000) |
                    ((t41_tstp_h(p, 12) << 16) & 0x70000) | ((t41_tstp_h(p, 14) << 20) & 0x700000) |
                    ((t41_tstp_h(p, 16) << 24) & 0x1000000));         /* 0x63d44..0x63dc4 */
    T41_TSTP_PUT(8, p[18] | (t41_tstp_h(p, 24) << 24) | ((t41_tstp_h(p, 20) << 8) & 0xffff) |
                    ((t41_tstp_h(p, 22) << 16) & 0xff0000));
    T41_TSTP_PUT(12, p[26] | (t41_tstp_h(p, 32) << 24) | ((t41_tstp_h(p, 28) << 8) & 0xffff) |
                     ((t41_tstp_h(p, 30) << 16) & 0xff0000));
    T41_TSTP_PUT(16, t41_tstp_w(p, 34));                                /* lwl 37 / lwr 34 */
    T41_TSTP_PUT(20, (t41_tstp_h(p, 38) & 0xf) | ((t41_tstp_h(p, 40) << 8) & 0xf00) |
                     ((t41_tstp_h(p, 42) << 12) & 0x1000) | ((t41_tstp_h(p, 44) << 16) & 0x70000) |
                     ((t41_tstp_h(p, 46) << 20) & 0x700000));
    T41_TSTP_PUT(32, t41_tstp_w(p, 48));                                /* lwl 51 / lwr 48 */
    T41_TSTP_PUT(36, (t41_tstp_h(p, 52) & 0xf) | ((t41_tstp_h(p, 54) << 8) & 0xf00) |
                     ((t41_tstp_h(p, 56) << 12) & 0x1000) | ((t41_tstp_h(p, 58) << 16) & 0x70000) |
                     ((t41_tstp_h(p, 60) << 20) & 0x700000));
    T41_TSTP_PUT(40, (t41_tstp_h(p, 62) & 1) | ((t41_tstp_h(p, 64) << 4) & 0x30) |
                     ((t41_tstp_h(p, 66) << 8) & 0x300));
    T41_TSTP_PUT(48, (t41_tstp_h(p, 68) & 1) | ((t41_tstp_h(p, 70) << 4) & 0x10) |
                     ((t41_tstp_h(p, 72) << 8) & 0x100));
    T41_TSTP_PUT(64, (t41_tstp_h(p, 74) & 7) | ((t41_tstp_h(p, 76) << 4) & 0x30));
    for (i = 0; i < 16; i++)                                            /* 0x80..0x8c: lwl/lwr 78 + 4i */
        T41_TSTP_PUT(80 + 4 * i, t41_tstp_w(p, 78 + 4 * i));
    T41_TSTP_PUT(144, t41_tstp_h(p, 142) & 3);
    T41_TSTP_PUT(160, t41_tstp_w(p, 144));
    T41_TSTP_PUT(164, t41_tstp_w(p, 148));
    T41_TSTP_PUT(168, t41_tstp_h(p, 152) & 3);                          /* 0x64108 jr.hb t9 tail call */
#undef T41_TSTP_PUT
    return n;
}

#endif /* TX_ISP_T41_TSTP_H */
