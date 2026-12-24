# T30 DIS block (openimp #2058) vs tx-isp-t30.ko (md5 0ca82de5):
#   dis_analyze_stats 0x36758: dir (sp+24) / res (sp+16) two words each -> out 6188..6200, stab +0x38 / +0x3a = dir x / y
#   dis_update_settings 0x36620: settings words 1 / 2 = grid cols / rows (0x366cc / 0x366d8)
#   validate_motion_vectors 0x375ac: 24-byte records (0x375c4 li s5,24), rows of cols records
#   iir_filter_v2 0x3707c: six state words .sbss +0x14..+0x28 (sp, fsp, csp x / y)
dis_analyze_stats dis_analyze_stats none st:6216:6208=0,1,2:6212=0,1:16=0,0x00700000:32=0,1:36=0,5
CALLS dis_update_settings:1 dis_analyze:2=0,0,1!2:8!3:8 dis_reset:1
GLOBAL stab stab 64
