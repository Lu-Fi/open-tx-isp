#include "../../../external/ingenic-sdk/7.x/isp/t20/compat/jz_proc.c"

/* the shared sinfo (driver/common/tx_isp_sinfo.c) asks for /proc/jz by this name on >= 5.17 */
struct proc_dir_entry *tx_isp_get_jz_proc_root(void)
{
	return get_jz_proc_root();
}
