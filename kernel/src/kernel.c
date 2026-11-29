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

#define TEST_PWM_PERIOD   1000   /* 1000 ticks at 1 MHz = 1 kHz, too fast to see flicker */
#define TEST_PWM_TIMER    2
#define TEST_PWM_CHANNEL  1
#define TEST_PWM_STEP     10
#define TEST_DELAY_LOOPS  20000

int kernel_main(void) {
    init_349(); // DO NOT REMOVE THIS LINE

    gpio_init(GPIO_A, 5, MODE_ALT, OUTPUT_PUSH_PULL, OUTPUT_SPEED_LOW, PUPD_NONE, ALT1);

    timer_start_pwm(TEST_PWM_PERIOD, 0, TEST_PWM_TIMER, TEST_PWM_CHANNEL);

    while (1) {
        for (uint32_t d = 0; d <= TEST_PWM_PERIOD; d += TEST_PWM_STEP) {
            timer_set_duty_cycle(TEST_PWM_TIMER, TEST_PWM_CHANNEL, d);
            for (volatile uint32_t i = 0; i < TEST_DELAY_LOOPS; i++);
        }
        for (int32_t d = TEST_PWM_PERIOD; d >= 0; d -= TEST_PWM_STEP) {
            timer_set_duty_cycle(TEST_PWM_TIMER, TEST_PWM_CHANNEL, d);
            for (volatile uint32_t i = 0; i < TEST_DELAY_LOOPS; i++);
        }
    }
    // /* LED: PA5 as normal output */
    // gpio_init(GPIO_A, 5, MODE_GP_OUTPUT, OUTPUT_PUSH_PULL, OUTPUT_SPEED_LOW, PUPD_NONE, ALT0);
    // /* Button: PC13 as input */
    // gpio_init(GPIO_C, 13, MODE_INPUT, OUTPUT_PUSH_PULL, OUTPUT_SPEED_LOW, PUPD_NONE, ALT0);
    // enable_exti(GPIO_C, 13, FALLING_EDGE);
}
