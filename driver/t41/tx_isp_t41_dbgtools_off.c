/* Empty hooks of the lab tools for builds without TX_ISP_T41_DEBUG_TOOLS (openimp #2169). */
#include <linux/fs.h>

void t41_heapwatch_mark(const char *step) { }
void t41_heapwatch_step(const char *where) { }
void t41_heapwatch_start(void) { }
void t41_heapwatch_decoys_arm(void) { }
void t41_heapwatch_stop(void) { }
void t41_heapwatch_census(const char *where) { }
void t41_procwatch_begin(void) { }
void t41_procwatch_add(void *pde, const struct file_operations *fops) { }
void t41_procwatch_start(void) { }
void t41_procwatch_stop(void) { }
int t41_rawinject_init(void) { return 0; }
void t41_rawinject_exit(void) { }
