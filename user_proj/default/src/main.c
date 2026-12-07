/** @file main.c
 *
 *  @brief  Lab 5 Fall 2024
 */
#include <349_lib.h>
#include <349_peripheral.h>
#include <349_threads.h>
#include <stdio.h>
#include <ctype.h>

#define UNUSED __attribute__((unused))

#define LEFT_TICKS_PER_REV 1311
#define RIGHT_TICKS_PER_REV 1314

#define TARGET_RPM 40L
#define NUM_MOTORS 2

/** @brief Index of the left motor in the speed arrays */
#define LEFT_IDX 0
/** @brief Index of the right motor in the speed arrays */
#define RIGHT_IDX 1
/** @brief RPM change per button press */
#define SPEED_STEP 5
#define MAX_TARGET_RPM 80

static volatile int32_t target_speed[NUM_MOTORS];
static volatile int32_t measured_speed[NUM_MOTORS];
static volatile int32_t err_val[NUM_MOTORS];

static volatile int32_t p_val[NUM_MOTORS];
static volatile int32_t i_val[NUM_MOTORS];
static volatile int32_t d_val[NUM_MOTORS];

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

//raises the target speed of both motors.
static void speed_up(void){
    if (target_speed[LEFT_IDX] + SPEED_STEP <= MAX_TARGET_RPM){
        target_speed[LEFT_IDX] += SPEED_STEP;
        target_speed[RIGHT_IDX] += SPEED_STEP;
    }
}

//lowers the target speed of both motors
static void speed_down(void){
    if (target_speed[LEFT_IDX] >= SPEED_STEP){
        target_speed[LEFT_IDX] -= SPEED_STEP;
        target_speed[RIGHT_IDX] -= SPEED_STEP;
    }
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
        long left_err = target_speed[LEFT_IDX] - left_rpm;
        err_val[LEFT_IDX] = left_err;
        long left_i = left_error_sum / 20L;
        long left_req_duty = 26L + left_err / 4L + left_i;
        p_val[LEFT_IDX] = left_err / 4L;
        i_val[LEFT_IDX] = left_i;
        d_val[LEFT_IDX] = 0;

        if (left_req_duty < 0) {
            left_req_duty = 0;
        } else if (left_req_duty > 30) {
            left_req_duty = 30;
        }

        int32_t current_right = right_ticks_cnt;
        int32_t change_right = current_right - prev_right;
        prev_right = current_right;

        long right_rpm = (600L * change_right) / RIGHT_TICKS_PER_REV;
        long right_err = target_speed[RIGHT_IDX] - right_rpm;
        err_val[RIGHT_IDX] = right_err;
        long right_i = right_error_sum / 20L;
        long right_req_duty = 26L + right_err / 4L + right_i;
        p_val[RIGHT_IDX] = right_err / 4L;
        i_val[RIGHT_IDX] = right_i;
        d_val[RIGHT_IDX] = 0;

        if (right_req_duty < 0) {
            right_req_duty = 0;
        } else if (right_req_duty > 30) {
            right_req_duty = 30;
        }

        measured_speed[LEFT_IDX] = left_rpm;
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
            // printf("STATS: L=%ld, R=%ld\r\n", left_rpm, right_rpm);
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

    char line[64];
    size_t len = 0;

    while (1){
        wait_until_next_period();
        
        for (int i = 0; i < 16; i++){
            int byte = uart_try_read();

            if (byte < 0){
                break;
            }

            if (byte == '\r' || byte == '\n'){
                if (len > 0){
                    line[len] = '\0';
                    printf("%s\r\n", line);
                    len = 0;
                }
            } else if (len < sizeof(line) - 1){
                line[len++] = (char)toupper((unsigned char)byte);
            }
        }

        printf("%ld, %ld, %ld, %ld\n",
        (long)target_speed[LEFT_IDX], (long)measured_speed[LEFT_IDX],
        (long)target_speed[RIGHT_IDX], (long)measured_speed[RIGHT_IDX]);
    }
}

// shows the error of both motors
void lcd_thread(void *arg){
    (void)arg;
    char line[17];
    uint32_t m = LEFT_IDX;

    while(1){
        wait_until_next_period();
        printf("LCD thread at tick: %lu\r\n", (unsigned long)get_time());

        snprintf(line, sizeof(line), "%c err: %ld",
                 (m == LEFT_IDX) ? 'L' : 'R', (long)err_val[m]);
        lcd_print_at(0, line);

        snprintf(line, sizeof(line), "P%ld I%ld D%ld",
                 (long)p_val[m], (long)i_val[m], (long)d_val[m]);
        lcd_print_at(1, line);

        m = (m == LEFT_IDX) ? RIGHT_IDX : LEFT_IDX;
    }
}

int main(UNUSED int argc, UNUSED char const *argv[])
{
    register_encoder_callback(LEFT_ENCODER, left_wheel_callback);
    register_encoder_callback(RIGHT_ENCODER, right_wheel_callback);

    target_speed[LEFT_IDX] = TARGET_RPM;
    target_speed[RIGHT_IDX] = TARGET_RPM;

    if (register_button_callback(BUTTON_UP, speed_up) != 0 ||
        register_button_callback(BUTTON_DOWN, speed_down) != 0){
        printf("register_button_callback failed\n");
        return -1;
    }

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


    printf("press enter to start\n");
    fflush(stdout);

    if (getchar() != '\n'){
        return 0;
    }

    return scheduler_start(1000);
}
