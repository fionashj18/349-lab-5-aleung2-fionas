/**
* @file systick.c
*
* @brief SysTick control functions
*
* @date  11 Oct 2026
*
* @author ashley leung (aleung2), fiona shi (fionas)
*/

#include <unistd.h>
#include <systick.h>
#include <syscall_thread.h>

/** @brief The SysTick Timer register map. */
struct systick_reg_map {
    volatile uint32_t STK_CTRL;
    volatile uint32_t STK_LOAD;
    volatile uint32_t STK_VAL;
    volatile uint32_t STK_CALIB;
};

/** @brief base address of the systick registers */
#define SYSTICK_BASE (struct systick_reg_map*) 0xE000E010
/** @brief CTRL bits */
#define SYSTICK_CTRL_ENABLE_ALL 7
/** @brief CTRL bit that enables the counter */
#define SYSTICK_CTRL_ENABLE 1

#define UNUSED __attribute__((unused))

volatile uint32_t systicks = 0;

void systick_init(uint32_t freq) {
    struct systick_reg_map *systick = SYSTICK_BASE;
    //stop counter while reprogramming it
    systick->STK_CTRL &= ~SYSTICK_CTRL_ENABLE;

    // setting the reload value
    systick->STK_LOAD = (BASE_FREQ / freq) - 1;

    // set current value to 0
    systick->STK_VAL = 0;

    // enable counter, int, set clksrc to proc clock
    systick->STK_CTRL |= SYSTICK_CTRL_ENABLE_ALL;
}

void systick_delay(UNUSED uint32_t ticks) {
    uint32_t start_tick = systick_get_ticks();
    while ((systick_get_ticks() - start_tick) < ticks){
        continue;
    }
}

uint32_t systick_get_ticks() {
    return systicks;
}

void systick_c_handler(void) {
    systicks++;
    scheduler_tick();
}

void systick_stop(void) {
    struct systick_reg_map *systick = SYSTICK_BASE;
    systick->STK_CTRL &= ~SYSTICK_CTRL_ENABLE_ALL;
}