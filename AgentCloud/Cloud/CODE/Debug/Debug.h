#ifndef __DEBUG_H__
#define __DEBUG_H__

#include <stdarg.h>		  //  标准头文件
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>
#include "esp_timer.h"
#include "driver/gpio.h"
#include "driver/uart.h"

#define RUN_LED_GPIO_PIN GPIO_NUM_8
//#define PWR_LED_GPIO_PIN GPIO_NUM_13

//按键引脚: 单片机上拉, 低电平有效
#define KEY_GPIO_PIN GPIO_NUM_6
//长按判定计数(调用周期10ms, 100次约1s)
#define KEY_LONG_PRESS_CNT 100

void LED_GPIO_Init(void);

void H_Debug_KeyInit(void);
void H_Debug_KeyHandle(void);

void Led_Timer(int time);
void SoftWareTimer(void);
void H_Debug(char *p,...);

uint64_t H_Debug_Timer(bool sta,uint8_t uint);

#endif
