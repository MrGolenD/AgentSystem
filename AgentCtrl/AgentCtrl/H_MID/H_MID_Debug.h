#ifndef __H_MID_DEBUG_H__
#define __H_MID_DEBUG_H__


#include "stm32f4xx_hal.h"
#include <stdarg.h>		  //  标准头文件
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include "H_BSP_UART.h"



#define DEBUG_EN

void Debug(char *p,...);

void SoftWareTimer(void);

void Led_Timer(int time);

void Buzzer_Timer(int time);

void H_MID_DWT_Init(uint32_t freq);

void H_MID_DWT_Delay_us(uint32_t time_us);


#endif
