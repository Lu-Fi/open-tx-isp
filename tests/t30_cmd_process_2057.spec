# apical_cmd_process (T30 stock 0x1edd8, openimp #2057): tail 0x1f1a0 jalr apical_api_read_buffer; 0x1f1a8 beqz v0
# skips the clear, so apical_api_buffer_data_size = 0 only when the read returned non-zero.  Commands 0..15 and
# out-of-range bytes from 0x2048, staged state + payload buffer compared.  Return: none (the vendor leaves the
# lui residue of the size address in v0; the callers ignore it).  api.data_size <= 4096 as command 7 enforces.
apical_cmd_process apical_cmd_process none
CALLS APICAL_READ_32:1=0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,0x1ff09,0xff0a,0x10a,0x2ff07,0xffffffff,0x12345678,0x10000,0xff00 APICAL_WRITE_32:2 apical_api_read_buffer:1=0,1,0x400 apical_command:4=0,5 apical_api_calibration:4=0,3
GLOBAL api api 12 w:8:0,1,16,4095,4096
GLOBAL api_cmd_buffer api_cmd_buffer 4096
GLOBAL apical_api_buffer_data_size apical_api_buffer_data_size 4
PTRSYM api_cmd_buffer
