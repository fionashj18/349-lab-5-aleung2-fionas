#include <exti.h>
#include <gpio.h>
#include <printk.h>
#include <rcc.h>
#include <nvic.h>
#include <encoder.h>
#include <syscall_thread.h>

/** @brief Pin number of the Nucleo user button (PC13) */
#define TEST_BUTTON_PIN 13
/** @brief Pin number of enca left motor */
#define ENCA1_PIN 0
/** @brief Pin number of encb left motor */
#define ENCB1_PIN 1
/** @brief Pin number of enca right motor */
#define ENCA2_PIN 4
/** @brief Pin number of encb right motor */
#define ENCB2_PIN 10
/** @brief Pin number of the Nucleo green LED (PA5) */
#define TEST_LED_PIN 5
/** @brief Number of speed buttons */
#define NUM_BUTTONS 2
#define DEBOUNCE_MS 200

/** @brief GPIO port/pin of each button [0]=up [1]=down */
static const gpio_port button_port[NUM_BUTTONS] = {GPIO_C, GPIO_B};
static const uint32_t button_pin[NUM_BUTTONS] = {7, 6};

static void (*button_callbacks[NUM_BUTTONS])(void);
static uint32_t last_press[NUM_BUTTONS];

/** @brief EXTI register map. */
struct exti
{
    volatile uint32_t imr;   /**< 00 Interrupt Mask Register */
    volatile uint32_t emr;   /**< 04 Event Mask Register */
    volatile uint32_t rtsr;  /**< 08 Rising trigger Selection */
    volatile uint32_t ftsr;  /**< 0C Falling trigger Selection */
    volatile uint32_t swier; /**< 10 Software Interrupt Event Register */
    volatile uint32_t pr;    /**< 14 Pending Register */
};

/** @brief System Config register map. */
struct syscfg
{
    volatile uint32_t memrmp;  /**< 00 Memory Remap */
    volatile uint32_t pmc;     /**< 04 Peripheral mode configuration */
    volatile uint32_t exti[4]; /**< 08-14 External interrupt configuration */
    volatile uint32_t cmpcr;   /**< 20 Compensation cell control */
};

#define EXTI_BASE ((struct exti *)0x40013C00)
#define SYSCFG_BASE ((struct syscfg *)0x40013800)

#define BITS_PER_EXTI 4

#define RCC_APB2_SYSCFG_EN (1 << 14)

#define LINES_PER_EXTICR 4
#define EXTICR_LINE_MASK 0xF
/** @brief Highest EXTI line with its own IRQ */
#define LAST_SINGLE_EXTI 4
/** @brief Highest EXTI line in the EXTI9_5 IRQ group*/
#define LAST_EXTI9_5 9
/** @brief IRQ number of EXTI0 */
#define EXTI0_IRQ 6
/** @brief IRQ number shared by EXTI lines 5-9 */
#define EXTI9_5_IRQ 23
/** @brief IRQ number shared by EXTI lines 10-15 */
#define EXTI15_10_IRQ 40

static uint32_t exti_irq_num(uint32_t channel) {
    if (channel <= LAST_SINGLE_EXTI) {
        return EXTI0_IRQ + channel;
    }
    if (channel <= LAST_EXTI9_5) {
        return EXTI9_5_IRQ;
    }
    return EXTI15_10_IRQ;
}

void enable_exti(gpio_port port, uint32_t channel, uint32_t edge){
    struct rcc_reg_map *rcc = RCC_BASE;
    struct syscfg *syscfg = SYSCFG_BASE;
    struct exti *exti = EXTI_BASE;
    uint32_t cr_idx = channel / LINES_PER_EXTICR;
    uint32_t cr_shift = (channel % LINES_PER_EXTICR) * BITS_PER_EXTI;
    uint32_t line = 1 << channel;

    rcc->apb2_enr |= RCC_APB2_SYSCFG_EN;

    syscfg->exti[cr_idx] &= ~(EXTICR_LINE_MASK << cr_shift);
    syscfg->exti[cr_idx] |= (uint32_t)port << cr_shift;

    exti->rtsr &= ~line;
    exti->ftsr &= ~line;
    if (edge == RISING_EDGE || edge == RISING_FALLING_EDGE) {
        exti->rtsr |= line;
    }
    if (edge == FALLING_EDGE || edge == RISING_FALLING_EDGE) {
        exti->ftsr |= line;
    }

    exti->pr = line;
    exti->imr |= line;

    nvic_irq(exti_irq_num(channel), IRQ_ENABLE);    
}

void disable_exti(uint32_t channel){
    struct exti *exti = EXTI_BASE;
    uint32_t line = 1 << channel;

    exti->imr &= ~line;
    exti->rtsr &= ~line;
    exti->ftsr &= ~line;
}

void exti_clear_pending_bit(uint32_t channel){
    EXTI_BASE->pr = 1 << channel;
}

// Note: Add your IRQ handlers here
void exti0_4_irq_handler(void){
    // left A
    if (EXTI_BASE->pr & (1 << ENCA1_PIN)){
        exti_clear_pending_bit(ENCA1_PIN);
        encoder_irq_handler_left();
    }
    // left B 
    if (EXTI_BASE->pr & (1 << ENCB1_PIN)){
        exti_clear_pending_bit(ENCB1_PIN);
        encoder_irq_handler_left();
    }
    // right A
    if (EXTI_BASE->pr & (1 << ENCA2_PIN)){
        exti_clear_pending_bit(ENCA2_PIN);
        encoder_irq_handler_right();
    }
}

//registers a callback for a button and enables its interrupt
int sys_register_button_callback(uint32_t button, void (*callback)(void)) {
    if (button >= NUM_BUTTONS) {
        return -1;
    }
    button_callbacks[button] = callback;
    gpio_init(button_port[button], button_pin[button], MODE_INPUT,
              OUTPUT_PUSH_PULL, OUTPUT_SPEED_LOW, PUPD_PULL_UP, ALT0);
    enable_exti(button_port[button], button_pin[button], FALLING_EDGE);
    return 0;
}

//handles one button press: clears its interrupt, debounces, runs its callback
static void handle_button(uint32_t button) {
    uint32_t now = sys_get_time();

    exti_clear_pending_bit(button_pin[button]);
    if (now - last_press[button] < DEBOUNCE_MS) {
        return;
    }
    last_press[button] = now;
    if (button_callbacks[button] != NULL) {
        button_callbacks[button]();
    }
}

void exti9_5_irq_handler(void){
    uint32_t pending = EXTI_BASE->pr;
    for (uint32_t i = 0; i < NUM_BUTTONS; i++) {
        if (pending & (1 << button_pin[i])) {
            handle_button(i);
        }
    }
}

void exti15_10_irq_handler(void) {
    uint32_t pending = EXTI_BASE->pr;

    if (pending & (1 << ENCB2_PIN)) {
        exti_clear_pending_bit(ENCB2_PIN);
        encoder_irq_handler_right();
    }
}