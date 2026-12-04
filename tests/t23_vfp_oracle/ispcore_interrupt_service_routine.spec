# openimp #1173: vendor ispcore_interrupt_service_routine vs tx-isp-t23.ko 7695c89c (registers at 0x10000: status word, channel FIFO polls empty after 0..2 entries; no tuning callbacks, no irq_func_cb)
ispcore_interrupt_service_routine ispcore_interrupt_service_routine v0 nest:0x100:0xb8=0x10000:0xd4=[nest:0x240:0x154=[nest:0x210:0x70=0,1,2:0x78=0x1111:0x13c=0x2222:0x200=0x3333]:0x160=0,0,0,1:0x170=0,1,2:0x17c=0,0,2,3,4:0x180=0,1:0x1ac=0,1,2:0x1c0=0:0x1dc=0,0x00030001,0x00000101,0x00010001:0x1e0=0,5,0xffffffff:0x1e4=0:0x134=0,1:0x11c=0,1:0xf4=7]
MAP 0x10000 0x100 0xb4=0x1001,0x2001,0x3007,0x300,0,0x1fff,0x1000,0x2000,0x7,0x3001
MAP 0x1d000 0x1000 0x138=0x12345,0x8000 0x158=0x23456,0x7 0x238=0x34567 0x258=0x45671 0x338=0x56789 0x358=0x6789a
POLL 0x1d13c 0,1,2
POLL 0x1d23c 0,1,2
POLL 0x1d33c 0,1
NOP isp_printf
KEEPV1
PTRSYM fs_work pre_frame_dequeue ch1_frame_dequeue_delay tv_frame_start tv_frame_start_next  # (ours never reads the pdq_interrupt byte: not compared)
GLOBAL direct_mode t23_ivdc_direct_mode 4 w:0:0,0,1
GLOBAL ivdc_vb_type ivdc_vb_type 1 w:0:0  # vendor: only a /proc write sets it; ours never does (constant 0)
GLOBAL frame_vb_measure frame_vb_measure 1 w:0:0,1,3
GLOBAL isp_ch0_pre_dequeue_time isp_ch0_pre_dequeue_time 4 w:0:0,1
GLOBAL csc_switch csc_switch 4 w:0:0
GLOBAL first_into first_into 4 w:0:0,1
GLOBAL isp_ch1_dequeue_delay_time isp_ch1_dequeue_delay_time 4 w:0:0,1
GLOBAL isp_day_night_switch_drop_frame_num isp_day_night_switch_drop_frame_num 4
GLOBAL isp_day_night_switch_drop_frame_cnt isp_day_night_switch_drop_frame_cnt 3
GLOBAL isp_err isp_err 4
GLOBAL isp_overflow isp_overflow 4
GLOBAL isp_breakfrm isp_breakfrm 4
GLOBAL isp_ip_frm_done isp_ip_frm_done 4
GLOBAL isp_ch0_frm_done isp_ch0_frm_done 4
GLOBAL isp_ch1_frm_done isp_ch1_frm_done 4
GLOBAL isp_ch2_frm_done isp_ch2_frm_done 4
GLOBAL ch1_buf ch1_buf 28
GLOBAL irq_func_cb irq_func_cb 128 w:0:0 w:4:0 w:8:0 w:12:0 w:16:0 w:20:0 w:24:0 w:28:0 w:32:0 w:36:0 w:40:0 w:44:0 w:48:0 w:52:0 w:56:0 w:60:0 w:64:0 w:68:0 w:72:0 w:76:0 w:80:0 w:84:0 w:88:0 w:92:0 w:96:0 w:100:0 w:104:0 w:108:0 w:112:0 w:116:0 w:120:0 w:124:0
CALLS private_schedule_work:1 exception_handle:0 tx_isp_send_event_to_remote:2@2:0x1c:w8,12,20 private_do_gettimeofday|do_gettimeofday:1 tisp_set_frame_drop:2 system_reg_write:2 mbus_to_bayer_write:1 tisp_top_sel:2
