#ifndef __DELAY_H
#define __DELAY_H

#include <stdint.h>

void     Delay_Init(void);
void     Delay_us(uint32_t xus);
void     Delay_ms(uint32_t xms);
uint32_t Delay_GetTick(void);       /* 上电至今毫秒数，供时间片调度 */
void     Delay_TickHandler(void);   /* 由 SysTick_Handler 调用，勿直接调用 */

#endif
