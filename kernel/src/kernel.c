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
#include "encoder.h"
#include "uart.h"

/** @brief UART baud rate for the serial console */
#define BAUD_RATE 115200

int kernel_main(void) {
    init_349(); // DO NOT REMOVE THIS LINE

    // left encoder init
    struct pin left_pin_a;
    left_pin_a.port = GPIO_A;
    left_pin_a.num = 0;
    left_pin_a.irq_num = 6;

    struct pin left_pin_b;
    left_pin_b.port = GPIO_A;
    left_pin_b.num = 1;
    left_pin_b.irq_num = 7;

    struct encoder_pin_attr left_enc;
    left_enc.encoder_pin_a = left_pin_a;
    left_enc.encoder_pin_b = left_pin_b;

    encoder_init(ENCODER_LEFT, &left_enc);

    // right encoder init
    struct pin right_pin_a;
    right_pin_a.port = GPIO_A;
    right_pin_a.num = 4;
    right_pin_a.irq_num = 10;

    struct pin right_pin_b;
    right_pin_b.port = GPIO_B;
    right_pin_b.num = 10;
    right_pin_b.irq_num = 40;

    struct encoder_pin_attr right_enc;
    right_enc.encoder_pin_a = right_pin_a;
    right_enc.encoder_pin_b = right_pin_b;

    encoder_init(ENCODER_RIGHT, &right_enc);
    
    uart_init(BAUD_RATE);
    enter_user_mode();
    return 0;
}
