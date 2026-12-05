#ifndef __H_DRV_VOC_H__
#define __H_DRV_VOC_H__


#include "stm32f4xx.h"



typedef struct
{
  //单次TVOC值
  uint32_t val;
  //TVOC平均值(ppb)
  double ppb;
}H_DRV_VOC_Data_t;


// uint8_t H_DRV_VOC_Init(void);

void H_DRV_VOC_Read();

extern H_DRV_VOC_Data_t VOC_Data;


#endif
