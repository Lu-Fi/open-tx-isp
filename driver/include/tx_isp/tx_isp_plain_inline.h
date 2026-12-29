/*
 * No include guard: every use starts a region, "#pragma pop_macro("inline")" ends it.
 *
 * Kernels before 5.4 define inline as always_inline.  A helper with ten callers is then in the module ten times,
 * also with CONFIG_CC_OPTIMIZE_FOR_SIZE.  In the region a "static inline" of the driver is a plain static function
 * and the compiler decides (openimp #2505).  __always_inline and explicit attributes keep their meaning.
 * Include the kernel headers outside of the region: their inlines stay as the kernel wants them.
 */
#pragma push_macro("inline")
#undef inline
#define inline __attribute__((unused)) notrace
