# hand spec (tr-t21d-1222, openimp #539): pdev platform_data (+0x58) points at a 4-byte module description; module->notify = &tx_isp_notify is a code address (PTRSYM)
tx_isp_module_init tx_isp_module_init v0 nest:0x60:0x58=[buf:16] buf:0x80
# RUN-OURS tx_isp_notify
NOP isp_printf
CALLS isp_printf:0
KEEPV1
GLOBAL globe_ispdev globe_ispdev 4
PTRSYM tx_isp_notify
