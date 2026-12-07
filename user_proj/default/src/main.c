/** @file main.c
 *
 *  @brief  Lab 5 Fall 2024
 */
#include <349_lib.h>
#include <349_peripheral.h>
#include <349_threads.h>
#include <stdio.h>

#define UNUSED __attribute__((unused))

#define LEFT_TICKS_PER_REV 1311
#define RIGHT_TICKS_PER_REV 1314

#define TARGET_RPM 40L
#define NUM_MOTORS 2

/** @brief Index of the left motor in the speed arrays */
#define LEFT_IDX 0
/** @brief Index of the right motor in the speed arrays */
#define RIGHT_IDX 1

static volatile int32_t target_speed[NUM_MOTORS];
static volatile int32_t measured_speed[NUM_MOTORS];
static volatile int32_t err_val[NUM_MOTORS];

static volatile int32_t left_ticks_cnt = 0;
static volatile int32_t right_ticks_cnt = 0;

void left_wheel_callback(uint32_t a, uint32_t b){
    static uint32_t prev_state = 4;
    uint32_t current_state = (a << 1) | b;
    if (prev_state == 4){
        prev_state = current_state;
        return;
    }

    if ((prev_state == 0 && current_state == 1) ||
        (prev_state == 1 && current_state == 3) || 
        (prev_state == 3 && current_state == 2) || 
        (prev_state == 2 && current_state == 0)){
        left_ticks_cnt--;
    }
    if ((prev_state == 0 && current_state == 2) ||
        (prev_state == 2 && current_state == 3) || 
        (prev_state == 3 && current_state == 1) || 
        (prev_state == 1 && current_state == 0)){
        left_ticks_cnt++;
    }

    prev_state = current_state;
}

void right_wheel_callback(uint32_t a, uint32_t b){
    static uint32_t prev_state = 4;
    uint32_t current_state = (a << 1) | b;
    if (prev_state == 4){
        prev_state = current_state;
        return;
    }

    if ((prev_state == 0 && current_state == 1) ||
        (prev_state == 1 && current_state == 3) || 
        (prev_state == 3 && current_state == 2) || 
        (prev_state == 2 && current_state == 0)){
        right_ticks_cnt++;
    }
    if ((prev_state == 0 && current_state == 2) ||
        (prev_state == 2 && current_state == 3) || 
        (prev_state == 3 && current_state == 1) || 
        (prev_state == 1 && current_state == 0)){
        right_ticks_cnt--;
    }

    prev_state = current_state;
}

void speed_sample_thread(void *arg){
    (void)arg;
    
    int32_t prev_left = left_ticks_cnt;
    int32_t prev_right = right_ticks_cnt;
    unsigned drive_periods = 0;
    long left_error_sum = 0;
    long right_error_sum = 0;

    uint32_t max = 0;

    while(1){
        wait_until_next_period();
        uint32_t start = thread_time();

        int32_t current_left = left_ticks_cnt;
        int32_t change_left = current_left - prev_left;
        prev_left = current_left;

        long left_rpm = (600L * change_left) / LEFT_TICKS_PER_REV;
        long left_err = TARGET_RPM - left_rpm;
        err_val[LEFT_IDX] = left_err;
        long left_i = left_error_sum / 20L;
        long left_req_duty = 26L + left_err / 4L + left_i;

        if (left_req_duty < 0) {
            left_req_duty = 0;
        } else if (left_req_duty > 30) {
            left_req_duty = 30;
        }

        int32_t current_right = right_ticks_cnt;
        int32_t change_right = current_right - prev_right;
        prev_right = current_right;

        long right_rpm = (600L * change_right) / RIGHT_TICKS_PER_REV;
        long right_err = TARGET_RPM - right_rpm;
        err_val[RIGHT_IDX] = right_err;
        long right_i = right_error_sum / 20L;
        long right_req_duty = 26L + right_err / 4L + right_i;

        if (right_req_duty < 0) {
            right_req_duty = 0;
        } else if (right_req_duty > 30) {
            right_req_duty = 30;
        }

        target_speed[LEFT_IDX] = TARGET_RPM;
        measured_speed[LEFT_IDX] = left_rpm;
        target_speed[RIGHT_IDX] = TARGET_RPM;
        measured_speed[RIGHT_IDX] = right_rpm;

        if (drive_periods < 50){
            motor_set(LEFT_MOTOR, (uint32_t)left_req_duty, MOTOR_FORWARD);
            if (!(left_req_duty == 30 && left_err > 0) &&
                !(left_req_duty == 0 && left_err < 0)) {
                left_error_sum += left_err;
            }
            motor_set(RIGHT_MOTOR, (uint32_t)right_req_duty, MOTOR_FORWARD);
            if (!(right_req_duty == 30 && right_err > 0) &&
                !(right_req_duty == 0 && right_err < 0)) {
                right_error_sum += right_err;
            }
            drive_periods++;
            printf("STATS: L=%ld, R=%ld\r\n", left_rpm, right_rpm);
        } else if (drive_periods == 50){
            motor_set(LEFT_MOTOR, 0, MOTOR_STOP);
            motor_set(RIGHT_MOTOR, 0, MOTOR_STOP);
            drive_periods++;
            printf("Both motors stopped, CPU ticks = %ld\n", max);
        }

        uint32_t end = thread_time();
        if (end - start > max){
            max = end - start;
        }
    }
}

void uart_thread(void *arg){
    (void)arg;

    while (1){
        wait_until_next_period();
        printf("%ld, %ld, %ld, %ld\n",
        (long)target_speed[LEFT_IDX], (long)measured_speed[LEFT_IDX],
        (long)target_speed[RIGHT_IDX], (long)measured_speed[RIGHT_IDX]);
    }
}

void lcd_thread(void *arg){
    (void)arg;

    while (1){
        wait_until_next_period();
        printf("LCD thread at tick: %lu\r\n", (unsigned long)get_time());
    }
}

// shows the error of both motors
void lcd_thread(void *arg){
    (void)arg;
    char line[17];

    while(1){
        wait_until_next_period();

        lcd_clear();

        snprintf(line, sizeof(line), "L err: %ld", (long)err_val[LEFT_IDX]);
        lcd_set_cursor(0, 0);
        lcd_print(line);

        snprintf(line, sizeof(line), "R err: %ld", (long)err_val[RIGHT_IDX]);
        lcd_set_cursor(1, 0);
        lcd_print(line);
    }
}

int main(UNUSED int argc, UNUSED char const *argv[])
{
    register_encoder_callback(LEFT_ENCODER, left_wheel_callback);
    register_encoder_callback(RIGHT_ENCODER, right_wheel_callback);

    if (thread_init(3, 256, NULL, 0) != 0){
        printf("thread_init failed\n");
        return -1;
    }
    
    if (thread_create(speed_sample_thread, 0, 10, 100, NULL) != 0){
        printf("thread_create failed\n");
        return -1;
    }

    if (thread_create(uart_thread, 1, 10, 100, NULL) != 0){
        printf("thread_create failed\n");
        return -1;
    }

    if (thread_create(lcd_thread, 2, 10, 1000, NULL) != 0){
        printf("thread_create failed\n");
        return -1;
    }

    if (thread_create(lcd_thread, 2, 20, 500, NULL) != 0){
        printf("thread_create failed\n");
        return -1;
    }

    printf("press enter to start\n");
    fflush(stdout);

    if (getchar() != '\n'){
        return 0;
    }

    return scheduler_start(1000);

    // printf("press enter to start\n");
    // int key = getchar();
    // if (key == '\n') {
    //     motor_set(RIGHT_MOTOR, 30, MOTOR_FORWARD);
    //     motor_set(LEFT_MOTOR, 30, MOTOR_FORWARD);
    //     printf("press enter to stop\n");
    //     key = getchar();
    //     motor_set(RIGHT_MOTOR, 100, MOTOR_STOP);
    //     motor_set(LEFT_MOTOR, 100, MOTOR_STOP);
    //     printf("press enter go backwards\n");
    //     key = getchar();
    //     motor_set(RIGHT_MOTOR, 30, MOTOR_BACKWARD);
    //     motor_set(LEFT_MOTOR, 30, MOTOR_BACKWARD);
    //     printf("press enter to stop\n");
    //     key = getchar();
    //     motor_set(RIGHT_MOTOR, 100, MOTOR_STOP);
    //     motor_set(LEFT_MOTOR, 100, MOTOR_STOP);
    // }
    
    // int32_t prev_left_ticks = left_ticks_cnt;
    // int32_t prev_right_ticks = right_ticks_cnt;
    // while (1)
    // {
    //     int32_t l_read_ticks = left_ticks_cnt;
    //     if (l_read_ticks != prev_left_ticks){
    //         printf("LEFT: %ld\n",(long)l_read_ticks);
    //     }
    //     prev_left_ticks = l_read_ticks;

    //     int32_t r_read_ticks = right_ticks_cnt;
    //     if (r_read_ticks != prev_right_ticks){
    //         printf("RIGHT: %ld\n",(long)r_read_ticks);
    //     }
    //     prev_right_ticks = r_read_ticks;
    // }

    // return RET_0349;
}
