#ifndef __MAIN_H__
#define __MAIN_H__

#include <stdio.h>
#include <stdbool.h>
#include "freeRTOS/FreeRTOS.h"
#include "freeRTOS/task.h"

typedef struct
{
  uint16_t time10ms; //10ms计时
  uint16_t time1000ms; //1000ms计时
}H_TimeFlag_T;

#endif
