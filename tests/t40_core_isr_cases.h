/* cases of t40_core_isr_2121_host.c */
static void cases_2121(void)
{
	int s;

	/* a FIFO that never reports empty: the frame may go, the 3A work of the acknowledged interrupt may not */
	for (s = 0; s < 2; s++) {
		reset();
		stuck = 1;
		irq(s ? 0 : 0x39, s ? 0x39 : 0);
		check(irqstatus + irqstatus_sec == 1 && (s ? irqstatus_sec : irqstatus) == 1, "stuck FIFO: no frame-done status work");
		check(cbs[42 * s] == 1 && cbs[42 * s + 3] == 1 && cbs[42 * s + 4] == 1 && cbs[42 * s + 5] == 1,
		      "stuck FIFO: the AE / AWB handlers of the interrupt did not run");
		check(reads[s][0] >= 5 && reads[s][0] <= 16, "stuck FIFO: the reads in the hard interrupt are not bounded to the FIFO size");
		check(tbl_[3 * s].pending == 0, "stuck FIFO: the dropped frame stays counted");
	}
	/* both sensors: the second one has a budget of its own */
	reset();
	stuck = 1;
	irq(1, 1);
	check(reads[0][0] == reads[1][0] && irqstatus == 1 && irqstatus_sec == 1, "stuck FIFO: sensor 1 pays for sensor 0");
	/* healthy: one frame, one buffer, all handlers */
	reset();
	push(0, 0, 1);
	irq(0x39, 0);
	check(nev == 1 && ev_ch[0] == 0 && ev_pad[0] == 0x100 && irqstatus == 1 && cbs[3] == 1 && tbl_[0].pending == 0, "one frame on channel 0");
	/* a frame that shares its entry with a partner: both counts are taken back, also on a bail */
	for (s = 0; s < 2; s++) {
		reset();
		tbl_[0].partner = 1; tbl_[0].users = 2; tbl_[1].pending = 1; tbl_[1].link = 1;
		if (s)
			stuck = 1;
		else
			push(0, 0, 1);
		irq(1, 0);
		check(tbl_[0].pending == 0 && tbl_[1].pending == 0, "shared frame: a count is left");
	}
}

static void cases(void)
{
	cases_2121();
}
