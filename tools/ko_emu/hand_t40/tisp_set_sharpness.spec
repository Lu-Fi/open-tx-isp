# hand spec (openimp #2132): the attribute byte of stock tisp_set_sharpness (e48557c2: tisp_tattr + 6 + channel) for all three
# entries.  The strength itself is not compared here: stock tisp_dmsc_sharpness_set is a NOP and ours leaves the DMSC alone as
# long as no tuning bank is loaded (tparamsN[0] is 0 in the object); the 11 gain nodes have their own code and tests.
tisp_set_sharpness tisp_set_sharpness none r:0:2 r:0:255
NOP isp_printf tisp_dmsc_sharpness_set
GLOBAL tisp_tattr tisp_tattr 4 p:0:64
