tisp_suspend_all tisp_suspend_all v0 u32
GLOBAL tpm_cb tpm_cb_storage 336 w:0:0 w:4:0 w:12:0 w:16:0 w:24:0 w:28:0 w:36:0 w:40:0 w:48:0 w:52:0 w:60:0 w:64:0 w:72:0 w:76:0 w:84:0 w:88:0 w:96:0 w:100:0 w:108:0 w:112:0 w:120:0 w:124:0 w:132:0 w:136:0 w:144:0 w:148:0 w:156:0 w:160:0 w:168:0 w:172:0 w:180:0 w:184:0 w:192:0 w:196:0 w:204:0 w:208:0 w:216:0 w:220:0 w:228:0 w:232:0 w:240:0 w:244:0 w:252:0 w:256:0 w:264:0 w:268:0 w:276:0 w:280:0 w:288:0 w:292:0 w:300:0 w:304:0 w:312:0 w:316:0 w:324:0 w:328:0
GLOBAL reg_list reg_list 4
CALLS private_vmalloc|vmalloc:1=alloc system_reg_read:1=0x11,0x2222,0x80000003 private_vfree:1
NOP isp_printf
