#ifndef ZBM_TEST_ZEPHYR_SPINLOCK_H
#define ZBM_TEST_ZEPHYR_SPINLOCK_H
#include <stdint.h>
typedef struct { volatile uint32_t value; } k_spinlock;
typedef uint32_t k_spinlock_key_t;
static inline k_spinlock_key_t k_spin_lock(k_spinlock *lock) { (void)lock; return 0; }
static inline void k_spin_unlock(k_spinlock *lock, k_spinlock_key_t key) { (void)lock; (void)key; }
#endif
