#ifndef __H_DRV_BLE04_H__
#define __H_DRV_BLE04_H__


#include "stm32f4xx_hal.h"
#include "H_APP_Cloud.h"
#include "H_BSP_UART.h"


typedef struct
{
	uint8_t  data[1024];	//  接收拼接缓存
	uint16_t data_len;		//  已接收长度
}H_APP_BleData_T;

void H_DRV_BLE_Init(void);

void BLE_Transmit(const char *p, ...);


void H_DRV_BLE_Receive_Handle(void);



#endif
