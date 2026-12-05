#ifndef __H_BSP_UART_H__
#define __H_BSP_UART_H__



#include "stm32f4xx_hal.h"

#include "freertos.h"
#include "cmsis_os2.h"
#include "semphr.h"

void H_BSP_UART_INIT(void);


void H_BSP_UART1_Block_Transmit(const uint8_t *pData, uint16_t Size);
void H_BSP_UART2_Block_Transmit(const uint8_t *pData, uint16_t Size);
void H_BSP_UART3_Block_Transmit(const uint8_t *pData, uint16_t Size);
void H_BSP_UART6_Block_Transmit(const uint8_t *pData, uint16_t Size);

void H_BSP_UART1_DMA_Transmit(const uint8_t *pData, uint16_t Size);
void H_BSP_UART2_DMA_Transmit(const uint8_t *pData, uint16_t Size);
void H_BSP_UART3_DMA_Transmit(const uint8_t *pData, uint16_t Size);
void H_BSP_UART6_DMA_Transmit(const uint8_t *pData, uint16_t Size);



#endif
