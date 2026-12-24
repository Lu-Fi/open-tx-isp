# T30 DIS block (openimp #2058) vs tx-isp-t30.ko (md5 0ca82de5):
#   dis_analyze_stats 0x36758: dir (sp+24) / res (sp+16) two words each -> out 6188..6200, stab +0x38 / +0x3a = dir x / y
#   dis_update_settings 0x36620: settings words 1 / 2 = grid cols / rows (0x366cc / 0x366d8)
#   validate_motion_vectors 0x375ac: 24-byte records (0x375c4 li s5,24), rows of cols records
#   iir_filter_v2 0x3707c: six state words .sbss +0x14..+0x28 (sp, fsp, csp x / y)
dis_update_settings dis_update_settings v0 st:6216:6208=0,1,2:16=0,0x00700000:20=0,3,0x11:24=0,4,0x1f
CALLS APICAL_READ_32:1=0,0x1f1f,0x1104,0x0304,0xffffffff,0x12345678 dis_get_settings:1!1:32 dis_set_settings:1@1:32
