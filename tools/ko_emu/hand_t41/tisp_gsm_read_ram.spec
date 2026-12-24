# tisp_gsm_read_ram (t41, openimp #1943): the two 256-word histogram tables (stock .bss s_gsm_hist0 / s_gsm_hist1, ours
# s_gsm_hist0_storage / s_gsm_hist1_storage) are compared, and the RAM port reads return changing words, so the store index
# and the 22-bit mask are seen.  The generated spec compared the register calls only.
tisp_gsm_read_ram tisp_gsm_read_ram v0 u32
NOP __private_spin_lock_irqsave private_spin_unlock_irqrestore
CALLS system_reg_write:2 system_reg_read:1=0x3fffff,1,0xffffffff,5,0x12345,0x400000,7
KEEPV1
GLOBAL s_gsm_hist0 s_gsm_hist0_storage 1024
GLOBAL s_gsm_hist1 s_gsm_hist1_storage 1024
