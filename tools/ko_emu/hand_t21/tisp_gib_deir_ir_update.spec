# hand state spec (openimp #539 pf-t21): DEIR enable word / ir mode 0,1 and small IR deltas so the interpolation branch runs both ways; gib_ir_mode is read-only (folded on our side), vendor uses its .data image
tisp_gib_deir_ir_update tisp_gib_deir_ir_update v0 r:0:64
CALLS tiziano_gib_deir_ir_interpolation:1
KEEPV1
GLOBAL tiziano_gib_config_line tiziano_gib_config_line 24 w:12:0,1,1,1,2
GLOBAL gib_ir_value gib_ir_value 8 w:4:0,8,32,64
GLOBAL trig_set_deir trig_set_deir 4 w:0:0,1
