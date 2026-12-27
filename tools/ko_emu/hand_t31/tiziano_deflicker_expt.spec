# hand spec (openimp #1882): anti-flicker node table (vendor tx-isp-t31.ko 0x530c0).  The automatic spec also draws a mains
# rate of 0 and a frame rate with a 0 half, on which the stock divide traps (the emulator runs on); ours gives an empty table
# there (docs/BEYOND_VENDOR.md, tests/check_t31_deflick_1882.sh).  Here: every other rate, any height and width.
tiziano_deflicker_expt tiziano_deflicker_expt none r:1:200 r:0x190001:0x19ffff r:0:0x2000 u32 out:480 out:4
tiziano_deflicker_expt tiziano_deflicker_expt none r:1:0x7fff r:0x10001:0x1ffff u32 u32 out:480 out:4
GLOBAL _flicker_t _flicker_t 24
GLOBAL IspAeFlag+24 data_a0df8 4
