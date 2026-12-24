/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T40 panic dump / flight recorder region check (Lu-Fi/openimp #1942, beyond vendor:
 * the stock tx-isp-t40.ko has no such recorder).  Pure logic, shared with the host
 * test tests/check_t40_fr_region_1942.c.
 *
 * The recorder writes uncached (KSEG1) into a 64 KB window.  It may only use a
 * window that lies completely inside the rmem= region of the running kernel
 * command line, is page aligned and is reachable through KSEG1 (< 512 MB).
 */
#ifndef TX_ISP_T40_FR_REGION_H
#define TX_ISP_T40_FR_REGION_H

#define T40_FR_REGION_SIZE  0x10000U      /* panic copy, fr/fr2 rings, big ring, MSCA snaps */
#define T40_FR_KSEG1_LIMIT  0x20000000ULL /* KSEG1ADDR() only maps the low 512 MB */
#define T40_FR_PAGE_MASK    0xfffU

/* 1 = [phys, phys + T40_FR_REGION_SIZE) may be used, 0 = refuse (recorder stays off) */
static inline int t40_fr_region_ok(uint32_t phys, uint32_t rmem_base, uint32_t rmem_size)
{
    uint64_t end = (uint64_t)phys + T40_FR_REGION_SIZE;
    uint64_t rmem_end = (uint64_t)rmem_base + rmem_size;

    if (!phys || (phys & T40_FR_PAGE_MASK))
        return 0;
    if (phys < rmem_base || end > rmem_end)
        return 0;
    if (end > T40_FR_KSEG1_LIMIT)
        return 0;
    return 1;
}

#endif
