#ifndef __UART_H__
#define __UART_H__

#include "string.h"
#include "driver/gpio.h"
#include "driver/uart.h"
#include "driver/uart_select.h"
#include "freeRTOS/FreeRTOS.h"
#include "freeRTOS/task.h"

#define UART_TX_GPIO_PIN GPIO_NUM_21
#define UART_RX_GPIO_PIN GPIO_NUM_20

void H_UART1_Init(void);

void H_UART1_Send(const void *data, size_t size);

void H_Uart_CallBack();

#endif
