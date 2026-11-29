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
#include "pwm.h"


int kernel_main(void) {
    init_349(); // DO NOT REMOVE THIS LINE

    while (1) {
    }
}
