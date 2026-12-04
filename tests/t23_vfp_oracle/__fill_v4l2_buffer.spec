# openimp #1173: vendor frame path, __fill_v4l2_buffer vs tx-isp-t23.ko 7695c89c (hand state spec: channel / vb2 records, list heads)
__fill_v4l2_buffer __fill_v4l2_buffer v0 nest:0x80:0x44=[buf:0x20]:0x48=0,1,2,3,4,5,6,0xfffffff0,0x80000003 buf:0x44
NOP isp_printf
GLOBAL direct_mode t23_ivdc_direct_mode 4 w:0:0,0,1,2
GLOBAL g_banks g_banks 4
CALLS tx_isp_send_event_to_remote:3=0,0,-515,-22,5 private_kfree|kfree:1 __private_spin_lock_irqsave:1 private_spin_unlock_irqrestore:2 private_wake_up_all:1
