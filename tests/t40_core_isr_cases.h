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

/* openimp #2464: n finished frames behind one status bit, on every output of both sensors */
static void cases_2464(void)
{
	int g, c, n, i, ok;

	for (g = 0; g < 2; g++)
		for (c = 0; c < 3; c++)
			for (n = 0; n <= 5; n++) {
				uint32_t merged = t40_msca_done_merged[c];

				reset();
				push(g, c, n);
				irq(g ? 0 : 1U << c, g ? 1U << c : 0);
				ok = nev == n && reads[g][c] == n;
				for (i = 0; i < nev; i++)
					ok &= ev_y[i] == entry[g][c][i][0] && ev_uv[i] == entry[g][c][i][1] && ev_ch[i] == 3U * g + c;
				if (!ok)
					printf("sensor %d output %d, %d frames: %d delivered, %d reads\n", g, c, n, nev, reads[g][c]);
				check(ok, "every finished frame is delivered once and in order");
				check(t40_msca_done_merged[c] - merged == (n ? n - 1U : 0), "merged frames counted");
				/* the next frame comes back with its own interrupt */
				nev = 0;
				push(g, c, 1);
				irq(g ? 0 : 1U << c, g ? 1U << c : 0);
				check(nev == 1 && ev_y[0] == entry[g][c][n][0], "the frame after a stall is delivered by its own interrupt");
			}
	for (g = 0; g < 2; g++)
		for (c = 1; c < 3; c++) {
			reset();
			stuck = 1;
			irq(g ? 0 : 1U << c, g ? 1U << c : 0);
			check(reads[g][c] >= 5 && reads[g][c] <= 16, "stuck FIFO: bounded reads on outputs 1 and 2");
		}
}

/* #2747: every acknowledged word counts as a source; 0 only without one (a line that stays up is switched off then) */
static void cases_2747(void)
{
	static const uint32_t at[4] = { 0x40028, 0x40038, 0x40068, 0x400a8 };
	int i;

	reset();
	irq(0, 0);
	check(answer == 0, "no source: not handled");
	for (i = 0; i < 4; i++) {
		reset();
		*(uint32_t *)(low + at[i]) = 0x40;
		answer = ispcore_interrupt_service_routine(dev_);
		check(answer == 1, "a source that was acknowledged is handled");
	}
}

static void cases(void)
{
	cases_2747();
	cases_2121();
	cases_2464();
}
