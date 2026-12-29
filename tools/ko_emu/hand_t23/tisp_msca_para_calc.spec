# T23 tisp_msca_para_calc (stock 0x187f4, openimp #1911): curve slope and shift from the four profile words of the channel, scaler steps.
# Channel and sizes as the callers check them (channel 0..2, no size 0: ours refuses the rest, stock divides by 0).
tisp_msca_para_calc tisp_msca_para_calc v0 u32 r:0:2 st:64:0x18=1,640,1280,1920,2304,4095:0x1c=1,360,720,1080,1296:0x20=1,320,640,1280,1920:0x24=1,180,360,720,1080
tisp_msca_para_calc tisp_msca_para_calc v0 u32 r:0:2 r:0:0
GLOBAL msca_ch0_scale_paras msca_ch0_scale_paras 32 w:0:150,0,1,449,900 w:4:450,0,150,1023,70000 w:8:128,0,64,255,1000 w:12:128,0,129,255,3000
GLOBAL msca_ch1_scale_paras msca_ch1_scale_paras 32 w:0:150,0,1,449,900 w:4:450,0,150,1023,70000 w:8:128,0,64,255,1000 w:12:128,0,129,255,3000
GLOBAL msca_ch2_scale_paras msca_ch2_scale_paras 32 w:0:150,0,1,449,900 w:4:450,0,150,1023,70000 w:8:128,0,64,255,1000 w:12:128,0,129,255,3000
KEEPV1
