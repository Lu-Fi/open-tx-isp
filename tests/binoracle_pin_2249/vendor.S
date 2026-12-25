/* openimp #2249 selftest: a stand-in "vendor module" (assembled as tx-isp-t21.ko). dirty leaves 0x5a5a in frame word
 * 188 of a 256-byte frame; Tiziano_defog_fpga returns its frame word 188 without writing it (the stock uninit read). */
	.set noreorder
	.text
	.globl dirty
dirty:	addiu $sp, $sp, -256
	li $t0, 0x5a5a
	sw $t0, 188($sp)
	addiu $sp, $sp, 256
	jr $ra
	move $v0, $zero
	.globl Tiziano_defog_fpga
Tiziano_defog_fpga:
	addiu $sp, $sp, -256
	lw $v0, 188($sp)
	addiu $sp, $sp, 256
	jr $ra
	nop
