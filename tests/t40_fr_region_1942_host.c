/* Host test for driver/t40/tx_isp_t40_fr_region.h (Lu-Fi/openimp #1942). */
#include <stdint.h>
#include <stdio.h>
#include FR_HDR

static int fails;
#define EXPECT(cond, msg) do { if (!(cond)) { printf("t40_fr_region_1942: FAIL %s\n", msg); fails++; } } while (0)

int main(void)
{
    /* Eufy T8416: rmem=170M@0x4000000 -> the documented window 0xe9f0000 is the last 64 KB */
    const uint32_t eb = 0x4000000U, es = 170U << 20;

    EXPECT(t40_fr_region_ok(0xe9f0000U, eb, es), "eufy tail accepted");
    EXPECT(t40_fr_region_ok(eb, eb, es), "rmem start accepted");
    EXPECT(!t40_fr_region_ok(0xe9f1000U, eb, es), "window past the rmem end refused");
    EXPECT(!t40_fr_region_ok(0xea00000U, eb, es), "window at the rmem end refused");
    EXPECT(!t40_fr_region_ok(eb - 0x1000U, eb, es), "window below the rmem base refused");
    EXPECT(!t40_fr_region_ok(0xe9f0800U, eb, es), "unaligned window refused");
    EXPECT(!t40_fr_region_ok(eb + 0x800U, eb, es), "unaligned window inside rmem refused");
    EXPECT(!t40_fr_region_ok(0, eb, es), "phys 0 refused");
    EXPECT(!t40_fr_region_ok(0, 0, es), "phys 0 refused even with rmem at 0");
    EXPECT(!t40_fr_region_ok(0xe9f0000U, eb, 0), "empty rmem refused");
    /* Wyze Cam 3 Pro (256 MB): rmem=96M@0x6000000, nmem behind it: the Eufy address is outside */
    EXPECT(!t40_fr_region_ok(0xe9f0000U, 0x6000000U, 96U << 20), "eufy address on another layout refused");
    EXPECT(t40_fr_region_ok(0xbff0000U, 0x6000000U, 96U << 20), "own tail on another layout accepted");
    /* qemu_t40nn: rmem=20M, Eufy address far outside */
    EXPECT(!t40_fr_region_ok(0xe9f0000U, 0x2c00000U, 20U << 20), "qemu layout refused");
    /* 32-bit wrap of phys + size must not pass */
    EXPECT(!t40_fr_region_ok(0xffff0000U, 0xf0000000U, 0x0fffffffU), "wrap refused");
    /* KSEG1 only maps 512 MB */
    EXPECT(!t40_fr_region_ok(0x20000000U, 0x10000000U, 0x20000000U), "above KSEG1 refused");
    EXPECT(t40_fr_region_ok(0x1fff0000U, 0x10000000U, 0x10000000U), "last KSEG1 window accepted");
    if (!fails)
        printf("t40_fr_region_1942: host OK\n");
    return fails ? 1 : 0;
}
