/** @file   syscall_thread.c
 *
 *  @brief  
 *
 *  @date   
 *
 *  @author 
 */

#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "syscall_thread.h"
#include "syscall_mutex.h"
#include "arm.h"
#include "systick.h"
#include "mpu.h"
#include "syscall.h"
#include <printk.h>


/** @brief      Initial XPSR value, all 0s except thumb bit. */
#define XPSR_INIT 0x1000000

/** @brief Interrupt return code to user mode using PSP.*/
#define LR_RETURN_TO_USER_PSP 0xFFFFFFFD
/** @brief Interrupt return code to kernel mode using MSP.*/
#define LR_RETURN_TO_KERNEL_MSP 0xFFFFFFF1



static kmutex_t mutexes[MAX_SUPP_MUTEXES];
static uint32_t num_mutexes;
static uint32_t mutex_capacity;

/**
 * @brief      Heap high and low pointers.
 */
//@{
extern char
  __thread_u_stacks_low,
  __thread_u_stacks_top,
  __thread_k_stacks_low,
  __thread_k_stacks_top;
//@}

/**
 * @brief      Precalculated values for UB test.
 */
float ub_table[] = {
  0.000, 1.000, .8284, .7798, .7568,
  .7435, .7348, .7286, .7241, .7205,
  .7177, .7155, .7136, .7119, .7106,
  .7094, .7083, .7075, .7066, .7059,
  .7052, .7047, .7042, .7037, .7033,
  .7028, .7025, .7021, .7018, .7015,
  .7012, .7009
};

/**
 * @struct user_stack_frame
 *
 * @brief  Stack frame upon exception.
 */
typedef struct {
  uint32_t r0;   /** @brief Register value for r0 */
  uint32_t r1;   /** @brief Register value for r1 */
  uint32_t r2;   /** @brief Register value for r2 */
  uint32_t r3;   /** @brief Register value for r3 */
  uint32_t r12;  /** @brief Register value for r12 */
  uint32_t lr;   /** @brief Register value for lr*/
  uint32_t pc;   /** @brief Register value for pc */
  uint32_t xPSR; /** @brief Register value for xPSR */
} interrupt_stack_frame;

/** @brief Context pushed by psv_asm_handler onto a thread's kernel stack. */
typedef struct {
  uint32_t svc_status;  /** @brief 1 if thread was mid SVC */
  uint32_t psp;
  uint32_t r4;
  uint32_t r5;
  uint32_t r6;
  uint32_t r7;
  uint32_t r8;
  uint32_t r9;
  uint32_t r10;
  uint32_t r11;
  uint32_t exc_return;
} saved_context_t;

/** @brief array containing all TCBs(indexed by priority) */
tcb_t g_thread_table[MAX_SUPP_THREADS];
/** @brief TCB of the currently running thread */
tcb_t *g_current_tcb = NULL;
/** @brief Next thread to run */
tcb_t *g_next_tcb = NULL;
/** @brief Number of threads created */
uint32_t g_thread_count = 0;
/** @brief Ticks since the scheduler started */
volatile uint32_t g_system_ticks = 0;
/** @brief True if the scheduler is running */
volatile bool g_kernel_started = false;
/** @brief max_threads given to thread_init */
uint32_t g_max_threads = 0;
/** @brief Size of each thread's stacks in bytes */
uint32_t g_stack_size = 0;

static bool g_stack_used[MAX_SUPP_THREADS - 2];
static bool g_pending_free[MAX_SUPP_THREADS - 2];

extern void thread_kill(void);
extern void idle_default(void);

/** @brief returns zero if it is not the idle thread  */
static int is_idle(tcb_t *tcb){
  return tcb == &g_thread_table[IDLE_IDX];
}

/** @brief returns zero if it is not the default thread  */
static int is_default(tcb_t *tcb){
  return tcb == &g_thread_table[DEFAULT_IDX];
}

void scheduler_tick(void) {
  if (!g_kernel_started) {
    return;
  }
  g_system_ticks++;

  // increment ticks of the thread that SysTick interrupted
  tcb_t *cur = g_current_tcb;
  if (!is_default(cur)) {
    cur->total_exec_time++;
  }
  if (!is_idle(cur) && !is_default(cur)) {
    cur->period_exec_time++;
    if (cur->period_exec_time >= cur->alloc_comp_time) {
      if (cur->held_mutexes != 0) {
        printk("warning: thread used up C while holding a mutex\n");
      }
      cur->state = STATE_WAITING;
    }
  }

  // move waiting thread to runnable during next period
  for (int i = 0; i < DEFAULT_IDX; i++) {
    tcb_t *t = &g_thread_table[i];
    if (!t->enabled) {
      continue;
    }
    if (g_system_ticks >= t->next_release) {
      t->next_release += t->period;
      t->period_exec_time = 0;
      if (t->state == STATE_WAITING) {
        t->state = STATE_RUNNABLE;
      }
    }
  }
  pend_pendsv();
}

static tcb_t *find_next_thread_to_run(void) {
  tcb_t *selected_thr = NULL;
  if (g_current_tcb->enabled && g_current_tcb->state == STATE_RUNNABLE){
    selected_thr = g_current_tcb;
  }

  for (int i = 0; i < DEFAULT_IDX; i++){
    bool enabled = g_thread_table[i].enabled;
    bool runnable = (g_thread_table[i].state == STATE_RUNNABLE);
    uint8_t d_priority = g_thread_table[i].d_priority;

    if (enabled && runnable){
      if (selected_thr == NULL 
        || d_priority < selected_thr->d_priority
        || (d_priority == selected_thr->d_priority
          && g_thread_table[i].held_mutexes != 0)){
        selected_thr = &g_thread_table[i];
      }
    }
  }

  if (selected_thr != NULL) {
    return selected_thr;
  }

  bool any_alive = false;

  for (int i = 0; i < DEFAULT_IDX; i++) {
    tcb_t *t = &g_thread_table[i];
    if (!t->enabled) {
      continue;
    }
    any_alive = true;
    if (t->state == STATE_RUNNABLE) {
      return t;
    }
  }
  return any_alive ? &g_thread_table[IDLE_IDX] : &g_thread_table[DEFAULT_IDX];
}

void mutex_pool_init(uint32_t max) {
    num_mutexes = 0;
    mutex_capacity = (max > 32) ? 32 : max;
}


void *pendsv_c_handler(void *context_ptr){
  g_current_tcb->msp = context_ptr;
  if (g_current_tcb->state == STATE_RUNNING) {
    g_current_tcb->state = STATE_RUNNABLE;
  }

  tcb_t *next;
  if (g_next_tcb != NULL && g_next_tcb->enabled && g_next_tcb->state == STATE_RUNNABLE){
    next = g_next_tcb;
  } else {
    next = find_next_thread_to_run();
  }
  g_next_tcb = NULL;
  
  if (is_default(next)) {
    g_kernel_started = false;
    systick_stop();
  }

  next->state = STATE_RUNNING;
  g_current_tcb = next;
  return next->msp;
}


int sys_thread_init(
  uint32_t max_threads,
  uint32_t stack_size,
  void *idle_fn,
  uint32_t max_mutexes
){
  mutex_pool_init(max_mutexes);
  if (max_threads > MAX_SUPP_THREADS - 2){
    return -1;
  }

  for (uint32_t i = 0; i < MAX_SUPP_THREADS - 2; i++) {
    g_stack_used[i] = false;
    g_pending_free[i] = false;
  }

  uint32_t stack_size_ceil = 1U << (mm_log2ceil_size(stack_size * 4));
  if (stack_size_ceil < 1024){
    stack_size_ceil = 1024;
  }
  uint32_t total_stack_size = (max_threads + 1) * stack_size_ceil;
  if (total_stack_size > MAX_SUPP_STACK_SIZE){
    return -1;
  }

  // initialize thread count, global 
  // system time, & current-thread pointer
  g_thread_count = 0;
  g_system_ticks = 0;
  g_kernel_started = false;
  g_current_tcb = &g_thread_table[DEFAULT_IDX];
  g_next_tcb = NULL;
  g_max_threads = max_threads;
  g_stack_size = stack_size_ceil;


  // initialize stack storage
  for (uint32_t i = 0; i < MAX_SUPP_THREADS; i++){
    g_thread_table[i].enabled = false;
    g_thread_table[i].psp = NULL;
    g_thread_table[i].msp = NULL;
    g_thread_table[i].held_mutexes = 0;
  }

  // initialize idle thread 
  tcb_t *idle_thr = &g_thread_table[IDLE_IDX];
  idle_thr->enabled = true;
  idle_thr->psp = (uint32_t *)(
      &__thread_u_stacks_top - max_threads * stack_size_ceil
  );
  idle_thr->msp = (uint32_t *)(
      &__thread_k_stacks_top - max_threads * stack_size_ceil
  );
  idle_thr->s_priority = IDLE_IDX;
  idle_thr->d_priority = IDLE_IDX;
  idle_thr->period = 0;
  idle_thr->next_release = 0;
  idle_thr->alloc_comp_time = 0xFFFFFFFF;
  idle_thr->total_exec_time = 0;
  idle_thr->period_exec_time = 0;
  idle_thr->state = STATE_RUNNABLE;

  interrupt_stack_frame *idle_user_frame = 
  (interrupt_stack_frame *)(
    (uint8_t *)idle_thr->psp - sizeof(interrupt_stack_frame)
  );
  idle_user_frame->r0 = 0;
  idle_user_frame->r1 = 0;
  idle_user_frame->r2 = 0;
  idle_user_frame->r3 = 0;
  idle_user_frame->r12 = 0;
  idle_user_frame->lr = (uint32_t)thread_kill;
  idle_user_frame->pc =
    (uint32_t)(idle_fn != NULL ? idle_fn : (void *)idle_default);
  idle_user_frame->xPSR = XPSR_INIT;

  idle_thr->psp = (uint32_t *)idle_user_frame;

  saved_context_t *idle_kernel_frame = 
  (saved_context_t *)(
    (uint8_t *)idle_thr->msp - sizeof(saved_context_t)
  );
  idle_kernel_frame->svc_status = 0;
  idle_kernel_frame->psp = (uint32_t)idle_user_frame;
  idle_kernel_frame->r4 = 0;
  idle_kernel_frame->r5 = 0;
  idle_kernel_frame->r6 = 0;
  idle_kernel_frame->r7 = 0;
  idle_kernel_frame->r8 = 0;
  idle_kernel_frame->r9 = 0;
  idle_kernel_frame->r10 = 0;
  idle_kernel_frame->r11 = 0;
  idle_kernel_frame->exc_return = LR_RETURN_TO_USER_PSP;

  idle_thr->msp = (uint32_t *)idle_kernel_frame;

  // initialize default thread
  tcb_t *def_thr = &g_thread_table[DEFAULT_IDX];
  def_thr->enabled = true;
  def_thr->s_priority = DEFAULT_IDX;
  def_thr->d_priority = DEFAULT_IDX;
  def_thr->period = 0;
  def_thr->next_release = 0;
  def_thr->alloc_comp_time = 0xFFFFFFFF;
  def_thr->total_exec_time = 0;
  def_thr->period_exec_time = 0;
  def_thr->state = STATE_RUNNABLE;


  return 0;
}

int sys_thread_create(
  void *fn,
  uint32_t prio,
  uint32_t C,
  uint32_t T,
  void *vargp
){
  // ub schedulability test 
  // ub sum for existing threads
  float sum = 0; 
  for (uint32_t i = 0; i < DEFAULT_IDX; i++){
    tcb_t *curr_thr = &g_thread_table[i];
    if ((curr_thr->enabled) && (curr_thr->period > 0)){
      // C / T
      sum += (float)curr_thr->alloc_comp_time / (float)curr_thr->period;
    }
  }

  if (C == 0 || T == 0 || C>T){
    return -1;
  }

  // ub for new thread
  float ub = (float)C / (float)T;
  if ((sum + ub) > ub_table[g_thread_count + 1]){ 
    return -1;
  }

  if (g_thread_count >= g_max_threads) {
    return -1;
  }

  if (prio > 13){
    return -1;
  }

  tcb_t *thread = &g_thread_table[prio];

  for (uint32_t i = 0; i < g_max_threads; i++) {
      if (g_pending_free[i]) {
          g_stack_used[i] = false;
          g_pending_free[i] = false;
      }
  }

  uint32_t stack_slot = 0;

  while (stack_slot < g_max_threads && g_stack_used[stack_slot]) {
      stack_slot++;
  }

  if (stack_slot == g_max_threads) {
      return -1;
  }

  if (prio >= DEFAULT_IDX || g_thread_table[prio].enabled) {
    return -1;
  }

  g_stack_used[stack_slot] = true;
  thread->stack_slot = stack_slot;
  thread->psp = (uint32_t *)(&__thread_u_stacks_top - stack_slot * g_stack_size);
  thread->msp = (uint32_t *)(&__thread_k_stacks_top - stack_slot * g_stack_size);
  thread->s_priority = prio;
  thread->d_priority = prio;
  thread->period = T;
  thread->next_release = g_system_ticks + T;
  thread->alloc_comp_time = C;
  thread->total_exec_time = 0;
  thread->period_exec_time = 0;
  thread->state = STATE_RUNNABLE;
  thread->held_mutexes = 0;
  thread->blocked_on = NO_MUTEX;

  // stack grows down, size of int stack frame is 8 * uint32_t
  interrupt_stack_frame *user_frame = 
  (interrupt_stack_frame *)(
    (uint8_t *)thread->psp - sizeof(interrupt_stack_frame)
  );

  user_frame->r0 = (uint32_t)vargp;
  user_frame->r1 = 0;
  user_frame->r2 = 0;
  user_frame->r3 = 0;
  user_frame->r12 = 0;
  user_frame->lr = (uint32_t)thread_kill;
  user_frame->pc = (uint32_t)fn;
  user_frame->xPSR = XPSR_INIT;

  thread->psp = (uint32_t *)user_frame;

  saved_context_t *kernel_frame = 
    (saved_context_t *)(
      (uint8_t *)thread->msp - sizeof(saved_context_t)
    );

  kernel_frame->svc_status = 0;
  kernel_frame->psp = (uint32_t)user_frame;
  kernel_frame->r4 = 0;
  kernel_frame->r5 = 0;
  kernel_frame->r6 = 0;
  kernel_frame->r7 = 0;
  kernel_frame->r8 = 0;
  kernel_frame->r9 = 0;
  kernel_frame->r10 = 0;
  kernel_frame->r11 = 0;
  kernel_frame->exc_return = LR_RETURN_TO_USER_PSP;

  thread->msp = (uint32_t *)kernel_frame;
  thread->enabled = true;

  g_thread_count++;
  return 0;
}

int sys_scheduler_start( uint32_t frequency ){
  g_system_ticks = 0;
  for (int i = 0; i < DEFAULT_IDX; i++) {
    tcb_t *t = &g_thread_table[i];
    if (t->enabled) {
      t->period_exec_time = 0;
      t->next_release = t->period;
    }
  }
  systick_init(frequency);
  g_kernel_started = true;
  pend_pendsv();
  return 0;
}

uint32_t sys_get_priority(){
  return g_current_tcb->d_priority;
}

uint32_t sys_get_time(){
  return g_system_ticks;
}

uint32_t sys_thread_time(){
  return g_current_tcb->total_exec_time;
}


void mutex_release_all(uint32_t thread_idx) { //used when thread is killed
  int state = save_interrupt_state_and_disable();

  for (uint32_t i = 0; i < num_mutexes; i++) {
    if (mutexes[i].locked_by == thread_idx) {
      mutexes[i].locked_by = NOT_LOCKED;
    }
  }
  restore_interrupt_state(state);
}

void sys_thread_kill(){
  if (is_default(g_current_tcb)) {
    sys_exit(-1);
  }

  if (is_idle(g_current_tcb)) {
    while (1) {
      wait_for_interrupt();
    }
  }

  g_pending_free[g_current_tcb->stack_slot] = true;
  mutex_release_all((uint32_t)(g_current_tcb - g_thread_table));
  g_current_tcb->held_mutexes = 0; 

  g_current_tcb->enabled = false;
  g_thread_count--;

  pend_pendsv();
}

void sys_wait_until_next_period(){
  if (g_current_tcb->held_mutexes != 0)
    printk("Warning: thread finished period while holding a mutex\n");
  if (is_idle(g_current_tcb)) {
    return;
  }
  g_current_tcb->state = STATE_WAITING;
  pend_pendsv();
}

kmutex_t *sys_mutex_init( uint32_t max_prio ) {
  int state = save_interrupt_state_and_disable();
  if (num_mutexes >= mutex_capacity){
      restore_interrupt_state(state);
      return NULL;
  }
  kmutex_t *m = &mutexes[num_mutexes];
  m->index = num_mutexes;
  num_mutexes++;
  m->prio_ceil = max_prio;
  m->locked_by = NOT_LOCKED;
  restore_interrupt_state(state);
  return m;
}

void sys_mutex_lock( kmutex_t *mutex ) {
  uint32_t thread_table_idx = (uint32_t)(g_current_tcb - g_thread_table);
  if (thread_table_idx == IDLE_IDX || thread_table_idx == DEFAULT_IDX){
    return;
  }

  if (mutex->prio_ceil > g_current_tcb->s_priority){
    printk("Warning: lock attempt by higher priority\n");
    sys_thread_kill();
    return;
  }

  if (mutex->locked_by == thread_table_idx){
    printk("Warning: mutex already locked by requesting thread\n");
    return;
  }

  while (mutex->locked_by != thread_table_idx){
    int state = save_interrupt_state_and_disable();
    if (mutex->locked_by == NOT_LOCKED){
      mutex->locked_by = thread_table_idx;
      g_current_tcb->held_mutexes |= 1U << mutex->index; 

      //raises the thread priority to the mutex ceiling
      if (mutex->prio_ceil < g_current_tcb->d_priority) {
        g_current_tcb->d_priority = mutex->prio_ceil;
      }

      restore_interrupt_state(state);
      return;
    }
    uint32_t owner_idx = mutex->locked_by;
    g_next_tcb = &g_thread_table[owner_idx];
    pend_pendsv();
    restore_interrupt_state(state);
  }
}

void sys_mutex_unlock( kmutex_t *mutex ) {
  uint32_t thread_table_idx = (uint32_t)(g_current_tcb - g_thread_table);
  int state = save_interrupt_state_and_disable();

  if (mutex->locked_by == thread_table_idx){
    mutex->locked_by = NOT_LOCKED;
    g_current_tcb->held_mutexes &= ~(1U << mutex->index);

    uint32_t p = g_current_tcb->s_priority;
    for (uint32_t i = 0; i < num_mutexes; i++) {
      if ((g_current_tcb->held_mutexes & (1U << i)) && mutexes[i].prio_ceil < p) {
        p = mutexes[i].prio_ceil;
      }
    }
    g_current_tcb->d_priority = p;
    pend_pendsv();
    restore_interrupt_state(state);
    return;
  } 
  restore_interrupt_state(state);
  printk("Warning: attempt to unlock mutex by unauthorized thread\n");
  return;
}
