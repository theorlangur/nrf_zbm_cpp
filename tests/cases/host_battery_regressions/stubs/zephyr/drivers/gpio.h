#ifndef ZBM_TEST_ZEPHYR_DRIVERS_GPIO_H
#define ZBM_TEST_ZEPHYR_DRIVERS_GPIO_H

#include <zboss_api.h>

#define GPIO_DISCONNECTED 0

inline int gpio_pin_configure(const struct device *, int, int)
{
    return RET_OK;
}

#endif
