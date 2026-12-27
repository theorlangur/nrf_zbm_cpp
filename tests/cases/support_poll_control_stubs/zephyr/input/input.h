#ifndef ZBM_TEST_ZEPHYR_INPUT_H
#define ZBM_TEST_ZEPHYR_INPUT_H
#define INPUT_KEY_A 1
#define INPUT_KEY_X 2
struct input_event
{
    int sync;
    int value;
    int code;
};
#endif
