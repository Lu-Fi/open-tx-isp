/* SPDX-License-Identifier: GPL-2.0 */
/*
 * IQ update lock of T23 (openimp #2100, beyond vendor).
 *
 * The EV / gain / CT driven blocks (CCM, BCSH, CLM, LSC, the gain curves) are
 * rewritten from the AE work, the AWB work, the custom AE ioctl and the tuning
 * controls.  Stock serialises EV and CT in one event thread
 * (tx-isp-t23.ko tisp_fw_process 0x1677c), its ioctls are unlocked.
 *
 * Order: tuning mutex -> this one -> t23_aelift_mutex / t23_adrlift_mutex /
 * t23x_awb_api_mutex.  A control that waits for the AE or AWB work gives it
 * up around the wait (t23_iq_drop / t23_iq_retake): the work needs it.
 */
#ifndef TX_ISP_T23_IQ_LOCK_H
#define TX_ISP_T23_IQ_LOCK_H

static DEFINE_MUTEX(t23_iq_mutex);
static struct task_struct *t23_iq_owner;

static void t23_iq_lock(void)
{
	mutex_lock(&t23_iq_mutex);
	ACCESS_ONCE(t23_iq_owner) = current;
}

static void t23_iq_unlock(void)
{
	ACCESS_ONCE(t23_iq_owner) = NULL;
	mutex_unlock(&t23_iq_mutex);
}

static bool t23_iq_drop(void)
{
	if (ACCESS_ONCE(t23_iq_owner) != current)
		return false;
	t23_iq_unlock();
	return true;
}

static void t23_iq_retake(bool dropped)
{
	if (dropped)
		t23_iq_lock();
}

#endif
