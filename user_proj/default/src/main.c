/** @file main.c
 *
 *  @brief  Lab 5 Fall 2024
 */
#include <349_lib.h>
#include <349_peripheral.h>
#include <349_threads.h>
#include <stdio.h>

#define UNUSED __attribute__((unused))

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

int main(UNUSED int argc, UNUSED char const *argv[])
{
    register_encoder_callback(LEFT_ENCODER, left_wheel_callback);
    register_encoder_callback(RIGHT_ENCODER, right_wheel_callback);
    
    printf("press enter to start\n");
    int key = getchar();
    if (key == '\n') {
        motor_set(RIGHT_MOTOR, 30, MOTOR_FORWARD);
        motor_set(LEFT_MOTOR, 30, MOTOR_FORWARD);
        printf("press enter to stop\n");
        key = getchar();
        motor_set(RIGHT_MOTOR, 100, MOTOR_STOP);
        motor_set(LEFT_MOTOR, 100, MOTOR_STOP);
        printf("press enter go backwards\n");
        key = getchar();
        motor_set(RIGHT_MOTOR, 30, MOTOR_BACKWARD);
        motor_set(LEFT_MOTOR, 30, MOTOR_BACKWARD);
        printf("press enter to stop\n");
        key = getchar();
        motor_set(RIGHT_MOTOR, 100, MOTOR_STOP);
        motor_set(LEFT_MOTOR, 100, MOTOR_STOP);
    }
    
    int32_t prev_left_ticks = left_ticks_cnt;
    int32_t prev_right_ticks = right_ticks_cnt;
    while (1)
    {
        int32_t l_read_ticks = left_ticks_cnt;
        if (l_read_ticks != prev_left_ticks){
            printf("LEFT: %ld\n",(long)l_read_ticks);
        }
        prev_left_ticks = l_read_ticks;

        int32_t r_read_ticks = right_ticks_cnt;
        if (r_read_ticks != prev_right_ticks){
            printf("RIGHT: %ld\n",(long)r_read_ticks);
        }
        prev_right_ticks = r_read_ticks;
    }

    return RET_0349;
}
