# isp_core_create_aisp (t41, openimp #1943): misc_register() also fails (-16 / 1), and the message level is recorded, so the
# error return and both messages are compared (stock 0xcb54).  With a callee that always returned 0 only one path ran.
isp_core_create_aisp isp_core_create_aisp v0 pbuf:512
# RUN-VENDOR private_misc_register
CALLS misc_register:2=0,-16,0,1 isp_printf:1
KEEPV1
GLOBAL aisp_misc_fops aisp_misc_fops 108
