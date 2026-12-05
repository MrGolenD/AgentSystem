#ifndef __H_DRV_AHT20_H__
#define __H_DRV_AHT20_H__





#include "stm32f4xx_hal.h"
#include "H_BSP_IIC.h"
#include "H_DRV_HMI.h"





typedef struct
{
    float humidity;
    float temperature;

} H_DRV_AHT20_Data_T;

// 初始化AHT20
uint8_t H_DRV_AHT20_Init(void);

// 读取温湿度数据
void H_DRV_AHT20_Read(void);


extern H_DRV_AHT20_Data_T AHT20_Data;

#endif
