# private_get_driver_interface (t31, openimp #1943): get_driver_common_interfaces() returns the interface block (MAP window) or NULL;
# flags_0 (+0) and flags_1 (+480) take a few values so that both the equal and the unequal pair occur (stock 0x1c8..0x1dc), and
# the NULL argument (stock 0x18c: -1) is a case of its own.  flags_0 == &printk is not reachable here (side-specific address).
private_get_driver_interface private_get_driver_interface v0 out:4
private_get_driver_interface private_get_driver_interface v0 r:0:0
NOP isp_printf
CALLS get_driver_common_interfaces:0=0x50002000,0 isp_printf:0
KEEPV1
MAP 0x50002000 0x200 0=1,2,0x80001000 480=1,2,0x80001000
