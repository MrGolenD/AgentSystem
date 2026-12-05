#ifndef __H_BSP_IIC_H__
#define __H_BSP_IIC_H__


#include "stm32f4xx_hal.h"

//I2C1的轮询超时时间
#define I2C1_POT_MS    (100)

HAL_StatusTypeDef H_BSP_I2C1M_SendByte(uint16_t DevAddr,uint8_t data);

HAL_StatusTypeDef H_BSP_I2C1M_SendBytes(uint16_t DevAddr,uint8_t* pdata,uint16_t length);

uint8_t H_BSP_I2C1M_ReadByte(uint16_t DevAddr);

HAL_StatusTypeDef H_BSP_I2C1M_ReadBytes(uint16_t DevAddr,uint8_t* pData,uint16_t length);

HAL_StatusTypeDef H_BSP_I2C1M_MemSendByte(uint16_t dev_addr,uint16_t mem_addr,uint16_t addr_size,uint8_t data);

HAL_StatusTypeDef H_BSP_I2C1M_MemSendBytes(uint16_t dev_addr,uint16_t mem_addr,uint16_t addr_size,uint8_t* pData,uint16_t length);

uint8_t H_BSP_I2C1M_MemReadByte(uint16_t dev_addr,uint16_t mem_addr,uint16_t addr_size);

HAL_StatusTypeDef H_BSP_I2C1M_MemReadBytes(uint16_t dev_addr,uint16_t mem_addr,uint16_t addr_size,uint8_t* pData,uint16_t length);


#endif
