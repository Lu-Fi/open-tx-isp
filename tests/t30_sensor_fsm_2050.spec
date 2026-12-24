# sensor_fsm_process_state (T30 stock 0x2d610, openimp #2050): jump table .rodata 0x19b0 = {2d660, 2d6a0, 2d674, 2d690,
# 2d6a0, 2d67c}: state 4 -> 5 (0x2d690 li s0,5), state 6 = flag +0xd8 test, else 1 (0x2d67c).  States 0..7, count / flag 0..2.
sensor_fsm_process_state sensor_fsm_process_state v0 st:0xdc:4=0,1,2,3,4,5,6,7:212=0,1,2:216=0,1,2
CALLS sensor_fsm_switch_state:2
