/**
 * @file   swi_stubs.S
 *
 * @brief  Stub functions for newlib and 349libc syscalls
 *
 * @date
 * @author
 */

.cpu cortex-m4
.syntax unified
.section .swi_stub
.thumb

#include "../../kernel/include/svc_num.h"

.thumb_func
.global _sbrk
_sbrk:
  svc   SVC_SBRK
  bx    lr

.thumb_func
.global _write
_write:
  svc   SVC_WRITE
  bx    lr

.thumb_func
.global _close
_close:
  svc   SVC_CLOSE
  bx    lr

.thumb_func
.global _fstat
_fstat:
  svc   SVC_FSTAT
  bx    lr

.thumb_func
.global _isatty
_isatty:
  svc   SVC_ISATTY
  bx    lr

.thumb_func
.global _lseek
_lseek:
  svc   SVC_LSEEK 
  bx    lr

.thumb_func
.global _read
_read:
  svc   SVC_READ
  bx    lr

.thumb_func
.global _exit
_exit:
  svc   SVC_EXIT
  bx    lr

.thumb_func
.type thread_init, %function
.global thread_init
thread_init:
  svc   SVC_THR_INIT
  bx    lr 

.thumb_func
.type thread_create, %function
.global thread_create
thread_create:
  svc   SVC_THR_CREATE
  bx    lr

.thumb_func
.type thread_kill, %function
.global thread_kill
thread_kill:
  svc   SVC_THR_KILL
  bx    lr

.thumb_func
.type scheduler_start, %function
.global scheduler_start
scheduler_start:
  svc   SVC_SCHD_START
  bx    lr

.thumb_func
.type mutex_init, %function
.global mutex_init
mutex_init:
  svc   SVC_MUT_INIT
  bx    lr

.thumb_func
.type mutex_lock, %function
.global mutex_lock
mutex_lock:
  svc   SVC_MUT_LOK
  bx    lr

.thumb_func
.type mutex_unlock, %function
.global mutex_unlock
mutex_unlock:
  svc   SVC_MUT_ULK
  bx    lr

.thumb_func
.type wait_until_next_period, %function
.global wait_until_next_period
wait_until_next_period:
  svc   SVC_WAIT
  bx    lr

.thumb_func
.global get_time
get_time:
  svc   SVC_TIME
  bx    lr

.thumb_func
.global get_priority
get_priority:
  svc   SVC_PRIORITY
  bx    lr

.thumb_func
.global thread_time
thread_time:
  svc   SVC_THR_TIME
  bx    lr

.thumb_func
.global servo_enable
servo_enable:
  svc   SVC_SERVO_ENABLE
  bx    lr

.thumb_func
.global servo_set
servo_set:
  svc   SVC_SERVO_SET
  bx    lr

.thumb_func
.global register_encoder_callback
register_encoder_callback:
  svc   SVC_REG_ENC_CALLBACK
  bx    lr

.thumb_func
.global motor_set
motor_set:
  svc   SVC_SET_MOTOR
  bx    lr

.global lcd_print_at
.thumb_func
lcd_print_at:
  svc SVC_LCD_PRINT_AT
  bx lr

.thumb_func
.global uart_try_read
uart_try_read:
  svc   SVC_UART_GET_BYTE
  bx    lr

.thumb_func
.global register_button_callback
register_button_callback:
  svc   SVC_REG_BTN_CALLBACK
  bx    lr

/* The following stubs are not required to be implemented */

.global _start
_start:
  bkpt

.global _kill
_kill:
  bkpt
  
.global _gettimeofday
_gettimeofday:
  bkpt

.global _times
_times:
  bkpt

.global _getpid
_getpid:
  bkpt

.thumb_func
.global idle_default
idle_default:
  wfi
  b idle_default
 
 
 