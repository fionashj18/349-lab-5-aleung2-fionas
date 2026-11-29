/**
 * @file     kernel.c
 *
 * @brief    Kernel entry point
 *
 */

#include "kernel.h"
#include "arm.h"
#include "motor_driver.h"
#include "exti.h"

int kernel_main(void) {
    init_349(); // DO NOT REMOVE THIS LINE
    /* LED: PA5 as normal output */
    gpio_init(GPIO_A, 5, MODE_GP_OUTPUT, OUTPUT_PUSH_PULL, OUTPUT_SPEED_LOW, PUPD_NONE, ALT0);
    /* Button: PC13 as input */
    gpio_init(GPIO_C, 13, MODE_INPUT, OUTPUT_PUSH_PULL, OUTPUT_SPEED_LOW, PUPD_NONE, ALT0);
    enable_exti(GPIO_C, 13, FALLING_EDGE);

    while (1) {
    }
    return 0;
}
