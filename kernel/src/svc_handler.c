/**
 * @file svc_handler.c
 *
 * @brief  decodes the system call number from the svc instruction    
 *
 * @date  oct 29, 2026 
 *
 * @author ashley leung (aleung2), fiona shi (fionas)    
 */

 #include <stdint.h>
 #include <debug.h>
 #include <syscall.h>
 #include <syscall_thread.h>
 #include <syscall_mutex.h>
 #include <svc_num.h>
 #include <servok.h>
 #include <encoder.h>
 #include <motor_driver.h>
 #include <lcd_driver.h>
 #include <exti.h>
 
 /** @brief Registers the hardware saves on the stack when svc runs */
 typedef struct {
   uint32_t r0;
   uint32_t r1;
   uint32_t r2;
   uint32_t r3;
   uint32_t r12;
   uint32_t lr;
   uint32_t pc;
   uint32_t xpsr;
 } stack_frame_t;
 
 /** @brief Size in bytes of a Thumb svc instruction */
 #define SVC_INSTR_SIZE 2
 /** @brief The svc number is the lower 8 bits of the instruction */
 #define SVC_NUM_MASK 0xFF
 
 void svc_c_handler(stack_frame_t *frame) {
   uint16_t *svc_instr = (uint16_t *)(frame->pc - SVC_INSTR_SIZE);
   int svc_number = *svc_instr & SVC_NUM_MASK;
 
   switch (svc_number) {
   case SVC_SBRK:
     frame->r0 = (uint32_t)sys_sbrk((int)frame->r0);
     break;
   case SVC_WRITE:
     frame->r0 = sys_write(
       (int)frame->r0, 
       (char *)frame->r1, 
       (int)frame->r2
     );
     break;
   case SVC_CLOSE:
   case SVC_FSTAT:
   case SVC_LSEEK:
     frame->r0 = (uint32_t)-1;
     break;
   case SVC_ISATTY:
     frame->r0 = 1;
     break;
   case SVC_READ:
     frame->r0 = sys_read(
       (int)frame->r0, 
       (char *)frame->r1, 
       (int)frame->r2
     );
     break;
   case SVC_EXIT:
     sys_exit((int)frame->r0);
     break;
   case SVC_THR_INIT:
     frame->r0 = sys_thread_init(
       (uint32_t)frame->r0, 
       (uint32_t)frame->r1,
       (void *)frame->r2,
       (uint32_t)frame->r3
     );
     break;
   case SVC_THR_CREATE:
     frame->r0 = sys_thread_create(
       (void *)frame->r0,
       (uint32_t)frame->r1,
       (uint32_t)frame->r2,
       (uint32_t)frame->r3,
       (void *)((uint32_t *)frame)[8]
     );
     break;
   case SVC_THR_KILL: 
     sys_thread_kill();
     break;
   case SVC_SCHD_START:
     frame->r0 = sys_scheduler_start(
       (uint32_t)frame->r0
     );
     break;
   case SVC_MUT_INIT:
     frame->r0 = (uint32_t)sys_mutex_init(
       (uint32_t)frame->r0
     );
     break;
   case SVC_MUT_LOK:
     sys_mutex_lock((kmutex_t *)frame->r0);
     break;
   case SVC_MUT_ULK:
     sys_mutex_unlock((kmutex_t *)frame->r0);
     break;
   case SVC_WAIT:
     sys_wait_until_next_period();
     break;
   case SVC_TIME:
     frame->r0 = sys_get_time();
     break;
   case SVC_PRIORITY:
     frame->r0 = sys_get_priority();
     break;
   case SVC_THR_TIME:
     frame->r0 = sys_thread_time();
     break;
   case SVC_SERVO_ENABLE:
     frame->r0 = sys_servo_enable(
       (uint8_t)frame->r0, 
       (uint8_t)frame->r1
     );
     break;
   case SVC_SERVO_SET:
     frame->r0 = sys_servo_set((uint8_t)frame->r0, (uint8_t)frame->r1);
     break;
   case SVC_REG_ENC_CALLBACK:
     frame->r0 = sys_register_encoder_callback(
      (uint32_t)frame->r0,
      (void (*)(uint32_t, uint32_t))frame->r1
     );
     break;
   case SVC_SET_MOTOR:
     frame->r0 = sys_motor_set(
      (enum motor_mapping)frame->r0,
      (uint32_t)frame->r1,
      (direction_t)frame->r2
     );
     break;
   case SVC_LCD_PRINT_AT:
     frame->r0 = sys_lcd_print_at(frame->r0, (char *)frame->r1);
     break;
   case SVC_UART_GET_BYTE:
     frame->r0 = sys_uart_get_byte();
     break;
   case SVC_REG_BTN_CALLBACK:
     frame->r0 = sys_register_button_callback(
       (uint32_t)frame->r0,
       (void (*)(void))frame->r1
     );
     break;
   default:
     DEBUG_PRINT("Not implemented: svc num %d\n", svc_number);
     ASSERT(0);
   }
 }