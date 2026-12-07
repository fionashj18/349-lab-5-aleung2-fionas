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
#include <i2c.h>
#include <lcd_driver.h>
#include <systick.h>

/** @brief UART baud rate for the serial console */
#define BAUD_RATE 115200

int kernel_main(void) {
    init_349(); // DO NOT REMOVE THIS LINE
    systick_init(1000);
    i2c_master_init(100);
    lcd_driver_init();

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

    // left motor init
    struct pin left_motor_in1; // d2
    left_motor_in1.port = GPIO_A;
    left_motor_in1.num = 10;
    left_motor_in1.irq_num = 0;

    struct pin left_motor_in2; // d7
    left_motor_in2.port = GPIO_A;
    left_motor_in2.num = 8;
    left_motor_in2.irq_num = 0;

    struct pin left_motor_en; // d3
    left_motor_en.port = GPIO_B;
    left_motor_en.num = 3;
    left_motor_en.irq_num = 0;

    struct motor_timer left_motor_timer;
    left_motor_timer.timer = 2;
    left_motor_timer.channel = 2;
    left_motor_timer.gpio_alt = ALT1;
    left_motor_timer.is_comp = false;

    struct motor_attr left_motor;
    left_motor.motor_in1 = left_motor_in1;
    left_motor.motor_in2 = left_motor_in2;
    left_motor.motor_en = left_motor_en;
    left_motor.timer = left_motor_timer;

    motor_init(LEFT_MOTOR, &left_motor, &left_enc);

    // right motor init
    struct pin right_motor_in1; // d8
    right_motor_in1.port = GPIO_A;
    right_motor_in1.num = 9;
    right_motor_in1.irq_num = 0;

    struct pin right_motor_in2; // d11
    right_motor_in2.port = GPIO_A;
    right_motor_in2.num = 7;
    right_motor_in2.irq_num = 0;

    struct pin right_motor_en; // d5
    right_motor_en.port = GPIO_B;
    right_motor_en.num = 4;
    right_motor_en.irq_num = 0;

    struct motor_timer right_motor_timer;
    right_motor_timer.timer = 3;
    right_motor_timer.channel = 1;
    right_motor_timer.gpio_alt = ALT2;
    right_motor_timer.is_comp = false;

    struct motor_attr right_motor;
    right_motor.motor_in1 = right_motor_in1;
    right_motor.motor_in2 = right_motor_in2;
    right_motor.motor_en = right_motor_en;
    right_motor.timer = right_motor_timer;

    motor_init(RIGHT_MOTOR, &right_motor, &right_enc);

    uart_init(BAUD_RATE);
    enter_user_mode();
    return 0;
}
