# private_driver_get_interface (t23, openimp #1943): private_get_driver_interface() fills the pfaces word it is given with NULL or
# a pointer (stock 0x9d88 returns pfaces ? 0 : -1); with a callee that left the word alone only one result occurred.
private_driver_get_interface private_driver_get_interface v0 
CALLS private_get_driver_interface:1!0:4:0=0,0x80001234,0
KEEPV1
GLOBAL pfaces pfaces 4
