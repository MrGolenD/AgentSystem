#ifndef __H_DRV_BROADCAST_H__
#define __H_DRV_BROADCAST_H__


#include "stm32f4xx_hal.h"
#include "H_BSP_UART.h"


void H_DRV_Broadcast_Init();

void H_DRV_Broadcast_Speak(uint8_t* msg);
void H_DRV_BroadVoice_Set(uint8_t vol);
uint8_t H_DRV_BroadSTA_Dete();


#endif

