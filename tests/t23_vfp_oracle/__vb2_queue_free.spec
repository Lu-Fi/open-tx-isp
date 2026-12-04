# openimp #1173: vendor frame path, __vb2_queue_free vs tx-isp-t23.ko 7695c89c (hand state spec: channel / vb2 records, list heads)
__vb2_queue_free __vb2_queue_free none nest:0x2a0:0x20c=0,1,0xff:0x1e8=0,1,2,4:0xe8=[nest:0x80:0x48=0,1,3]:0xec=[nest:0x80:0x48=0,1,3]:0xf0=[nest:0x80:0x48=0,1,3]:0xf4=[nest:0x80:0x48=0,1,3] r:0:4
NOP isp_printf
GLOBAL direct_mode t23_ivdc_direct_mode 4 w:0:0,0,1,2
GLOBAL g_banks g_banks 4
CALLS tx_isp_send_event_to_remote:3=0,0,-515,-22,5 private_kfree|kfree:1 __private_spin_lock_irqsave:1 private_spin_unlock_irqrestore:2 private_wake_up_all:1
