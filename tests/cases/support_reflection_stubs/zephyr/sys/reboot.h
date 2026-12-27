#ifndef ZBM_TEST_ZEPHYR_REBOOT_H
#define ZBM_TEST_ZEPHYR_REBOOT_H
#define SYS_REBOOT_WARM 0
static inline void sys_reboot(int type) { (void)type; }
#endif
