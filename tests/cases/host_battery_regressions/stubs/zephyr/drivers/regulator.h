#ifndef ZBM_TEST_ZEPHYR_DRIVERS_REGULATOR_H
#define ZBM_TEST_ZEPHYR_DRIVERS_REGULATOR_H

#include <zboss_api.h>

inline int regulator_enable(const struct device *)
{
    return RET_OK;
}

inline int regulator_disable(const struct device *)
{
    return RET_OK;
}

#endif
