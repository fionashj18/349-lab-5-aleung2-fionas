#include <printk.h>
#include <pwm.h>
#include <rcc.h>
#include <unistd.h>
#include <timer.h>

/** @brief Advanced control timer number */
#define TIM1_NUM 1
/** @brief First general-purpose timer; TIM2-TIM5 use RCC bits 0-3 */
#define FIRST_TIMER 2

/** @brief 16 MHz / 16 */
#define PWM_PRESCALER 16
/** @brief TIM1 clock enable bit in APB2ENR */
#define RCC_APB2ENR_TIM1EN (1 << 0)
/** @brief Counter enable bit in CR1 */
#define TIM_CR1_CEN (1 << 0)
/** @brief Autoreload preload enable bit in CR1 */
#define TIM_CR1_ARPE (1 << 7)
/** @brief Update generation bit in EGR */
#define TIM_EGR_UG (1 << 0)
/** @brief PWM mode 1 value for OCxM field in CCMR */
#define TIM_OCM_PWM1 0x6
/** @brief Bit offset of OCxM field in CCMR */
#define TIM_OCM_SHIFT 4
/** @brief Output compare preload enable bit in CCMR */
#define TIM_OCPE (1 << 3)
/** @brief Mask for one channels bits in CCMR */
#define TIM_CCMR_CH_MASK 0xFF
/** @brief Number of channels per CCMR register */
#define CHANNELS_PER_CCMR 2
/** @brief Number of bits per channel in CCMR */
#define CCMR_BITS_PER_CH 8
/** @brief Number of bits per channel in CCER */
#define CCER_BITS_PER_CH 4
/** @brief Output enable bit in CCER */
#define TIM_CCER_CCE (1 << 0)
/** @brief Complementary output enable bit in CCER */
#define TIM_CCER_CCNE (1 << 2)
/** @brief Main output enable bit in BDTR for TIM1 */
#define TIM_BDTR_MOE (1 << 15)


/** @brief TIM1 register map */
struct tim1 {
    volatile uint32_t cr1;     /**< 00 Control Register 1 */
    volatile uint32_t cr2;     /**< 04 Control Register 2 */
    volatile uint32_t smcr;    /**< 08 Slave Mode Control */
    volatile uint32_t dier;    /**<*< 0C DMA/Interrupt Enable */
    volatile uint32_t sr;      /**< 10 Status Register */
    volatile uint32_t egr;     /**< 14 Event Generation */
    volatile uint32_t ccmr[2]; /**< 18-1C Capture/Compare Mode */
    volatile uint32_t ccer;    /**< 20 Capture/Compare Enable */
    volatile uint32_t cnt;     /**< 24 Counter Register */
    volatile uint32_t psc;     /**< 28 Prescaler Register */
    volatile uint32_t arr;     /**< 2C Auto-Reload Register */
    volatile uint32_t rcr;     /**< 30 Repetition Counter Register */
    volatile uint32_t ccr[4];  /**< 34-40 Capture/Compare */
    volatile uint32_t bdtr;    /**< 44 Break and Dead-Time Register */
    volatile uint32_t dcr;     /**< 48 DMA Control Register */
    volatile uint32_t dmar;    /**< 4C DMA address for full transfer Register */
};

/** @brief TIM2-5 register map */
struct tim2_5 {
    volatile uint32_t cr1;        /**< 00 Control Register 1 */
    volatile uint32_t cr2;        /**< 04 Control Register 2 */
    volatile uint32_t smcr;       /**< 08 Slave Mode Control */
    volatile uint32_t dier;       /**< 0C DMA/Interrupt Enable */
    volatile uint32_t sr;         /**< 10 Status Register */
    volatile uint32_t egr;        /**< 14 Event Generation */
    volatile uint32_t ccmr[2];    /**< 18-1C Capture/Compare Mode */
    volatile uint32_t ccer;       /**< 20 Capture/Compare Enable */
    volatile uint32_t cnt;        /**< 24 Counter Register */
    volatile uint32_t psc;        /**< 28 Prescaler Register */
    volatile uint32_t arr;        /**< 2C Auto-Reload Register */
    volatile uint32_t reserved_1; /**< 30 */
    volatile uint32_t ccr[4];     /**< 34-40 Capture/Compare */
    volatile uint32_t reserved_2; /**< 44 */
    volatile uint32_t dcr;        /**< 48 DMA Control Register */
    volatile uint32_t dmar; /**< 4C DMA address for full transfer Register */
    volatile uint32_t or ;  /**< 50 Option Register */
};

uint8_t IS_COMP = 0;

#define TIM1_BASE ((struct tim1 *) 0x40010000) // TIMER 1 address


struct tim2_5* const timer_base_pwm[] = {(void *)0x0,   // N/A - Don't fill out
                                     (void *)0x0,   // N/A - Don't fill out
                                     (void *)0x40000000,    // TIMER 2 address
                                     (void *)0x40000400,    // TIMER 3 address
                                     (void *)0x40000800,    // TIMER 4 address
                                     (void *)0x40000C00};   // TIMER 5 address

static struct tim2_5 *get_timer(uint32_t timer) {
    if (timer == TIM1_NUM) {
        return (struct tim2_5 *)TIM1_BASE;
    }
    return timer_base_pwm[timer];
}

void timer_start_pwm(uint32_t period, uint32_t duty_cycle, uint32_t timer, uint32_t channel) {
    struct tim2_5 *tim = get_timer(timer);
    struct rcc_reg_map *rcc = RCC_BASE;
    uint32_t ch = channel - 1;
    uint32_t ccmr_idx = ch / CHANNELS_PER_CCMR;
    uint32_t ccmr_shift = (ch % CHANNELS_PER_CCMR) * CCMR_BITS_PER_CH;
    uint32_t ccer_enable = IS_COMP ? TIM_CCER_CCNE : TIM_CCER_CCE;

    if (duty_cycle > period) {
        duty_cycle = period;
    }

    if (timer == TIM1_NUM) {
        rcc->apb2_enr |= RCC_APB2ENR_TIM1EN;
    } else {
        rcc->apb1_enr |= 1 << (timer - FIRST_TIMER);
    }
    tim->cr1 &= ~TIM_CR1_CEN;

    tim->psc = PWM_PRESCALER - 1;
    tim->arr = period - 1;
    tim->ccr[ch] = duty_cycle;

    tim->ccmr[ccmr_idx] &= ~(TIM_CCMR_CH_MASK << ccmr_shift);
    tim->ccmr[ccmr_idx] |= ((TIM_OCM_PWM1 << TIM_OCM_SHIFT) | TIM_OCPE) << ccmr_shift;

    tim->ccer |= ccer_enable << (ch * CCER_BITS_PER_CH);

    if (timer == TIM1_NUM) {
        TIM1_BASE->bdtr |= TIM_BDTR_MOE;
    }

    tim->cr1 |= TIM_CR1_ARPE;
    tim->cnt = 0;
    tim->egr = TIM_EGR_UG;
    tim->cr1 |= TIM_CR1_CEN;
}

void timer_disable_pwm(uint32_t timer, uint32_t channel) {
    struct tim2_5 *tim = get_timer(timer);
    uint32_t ch = channel - 1;

    tim->ccr[ch] = 0;
    tim->ccer &= ~((TIM_CCER_CCE | TIM_CCER_CCNE) << (ch * CCER_BITS_PER_CH));

    if (tim->ccer == 0) {
        tim->cr1 &= ~TIM_CR1_CEN;
    }
}

void timer_set_duty_cycle(uint32_t timer, uint32_t channel, uint32_t duty_cycle) {
    struct tim2_5 *tim = get_timer(timer);
    uint32_t period = tim->arr + 1;

    if (duty_cycle > period) {
        duty_cycle = period;
    }
    tim->ccr[channel - 1] = duty_cycle;
}

