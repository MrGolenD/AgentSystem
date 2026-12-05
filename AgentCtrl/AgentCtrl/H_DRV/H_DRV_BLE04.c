#include "H_DRV_BLE04.h"
#include <stdarg.h>		  //  标准头文件
#include <stdio.h>
#include <string.h>

//BLE04模块电源引脚
#define BLE_PWR_Pin       GPIO_PIN_7
#define BLE_PWR_GPIO_Port GPIOA

//帧结束符(ESP32侧每帧末尾追加";;;")
#define BLE04_FRAME_END_STR  ";;;"
#define BLE04_FRAME_END_LEN  (sizeof(BLE04_FRAME_END_STR) - 1)

extern UART_HandleTypeDef huart2;
extern uint8_t  uart2RxBuffer[256];	//  定义于 H_BSP_UART.c
extern uint16_t uart2_len;			//  定义于 H_BSP_UART.c

//BLE04接收拼接缓存
static H_APP_BleData_T BleData =
{
	.data     = {0},
	.data_len = 0,
};

/**
  * @brief  向BLE04发送数据(类printf,阻塞发送)
  * @param  p    格式化字符串
  * @param  ...  可变参数
  * @return 无
  * @note   经串口2发送
  */
void BLE_Transmit(const char *p, ...)
{
	// 格式化可变变量字符串缓存
	static char FormatBuf[128];

	/*  格式化数据  */
	va_list ap;
	va_start(ap, p);
	vsnprintf(FormatBuf, sizeof(FormatBuf), p, ap);
	va_end(ap);

	H_BSP_UART2_Block_Transmit((uint8_t *)FormatBuf, strlen(FormatBuf));
}

/**
  * @brief  BLE04模块初始化
  * @param  无
  * @return 无
  * @note   上电后下发AT配置,ESP32按从机名称"Agent"扫描连接
  */
void H_DRV_BLE_Init(void)
{
	// 模块上电
	HAL_GPIO_WritePin(BLE_PWR_GPIO_Port, BLE_PWR_Pin, GPIO_PIN_SET);

	// 进入AT模式(BLE04位于串口2,进入指令与AT指令同口发送)
	H_BSP_UART2_Block_Transmit((uint8_t *)"+++", 3);
	HAL_Delay(100);
	H_BSP_UART2_Block_Transmit((uint8_t *)"atk", 3);

	// 配置从机名称
	BLE_Transmit("AT+NAME=Agent\r\n");
	HAL_Delay(300);
	// 设置从机普通广播模式
	BLE_Transmit("AT+MODE=0\r\n");
	HAL_Delay(500);
}

/**
  * @brief  BLE04接收处理(BLE任务内调用)
  * @param  无
  * @return 无
  * @note   将DMA数据按"结束符拼接成帧后交上层处理,
  *         处理完成清空DMA缓冲区并重启接收
  */
void H_DRV_BLE_Receive_Handle(void)
{
	uint16_t i;
	// 先快照长度,避免处理期间被ISR更新
	uint16_t len = uart2_len;

	// 有数据则拼接处理
	if(len > 0)
	{
		for(i = 0; i < len; i++)
		{
			// 缓冲区溢出保护:清空重新拼接
			if(BleData.data_len >= sizeof(BleData.data) - 1)
			{
				memset(BleData.data, 0, sizeof(BleData.data));
				BleData.data_len = 0;
				break;
			}
			// 写入帧缓存
			BleData.data[BleData.data_len++] = uart2RxBuffer[i];

			// 检测结束符 ;;;
			if(BleData.data_len >= BLE04_FRAME_END_LEN &&
			   strncmp((char *)&BleData.data[BleData.data_len - BLE04_FRAME_END_LEN],
			           BLE04_FRAME_END_STR, BLE04_FRAME_END_LEN) == 0)
			{
				// 去掉结束符,补字符串结束符
				BleData.data_len -= BLE04_FRAME_END_LEN;
				BleData.data[BleData.data_len] = '\0';
				// 上层业务处理
				H_APP_Cloud_Data_Handle(BleData.data);

				// 清空缓存,准备下一帧
				memset(BleData.data, 0, sizeof(BleData.data));
				BleData.data_len = 0;
				break;
			}
		}
	}

	// 清空DMA缓冲区并重启接收
	memset(uart2RxBuffer, 0, sizeof(uart2RxBuffer));
	uart2_len = 0;
	HAL_UARTEx_ReceiveToIdle_DMA(&huart2, uart2RxBuffer, sizeof(uart2RxBuffer));
}
