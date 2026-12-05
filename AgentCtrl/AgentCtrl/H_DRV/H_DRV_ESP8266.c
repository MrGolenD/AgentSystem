#include "H_DRV_ESP8266.h"
#include <stdarg.h>		  //  标准头文件
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

extern UART_HandleTypeDef huart3;
extern uint8_t uart3RxBuffer[512];

static uint8_t ESP_Buf[512];

//向ESP发送数据 类printf
void ESP_Transmit(char *p,...)
{
	// 格式化可变变量字符串缓存
	static char  FormatBuf[128];
	/*  格式化数据  */
	va_list ap;
	va_start(ap,p);
	vsprintf(FormatBuf,p,ap);
	va_end(ap);	
	
	H_BSP_UART3_Block_Transmit((uint8_t *)FormatBuf,strlen(FormatBuf));
}

//消息检测分类
void Infor_Classify()
{
	//检测预设
	const char HCOULD_PREFIX[] = "HCOULD:";
  const char HAGENT_PREFIX[] = "HAGENT:";
	
	
	//匹配到原子云数据
	if (strncmp((const char *)ESP_Buf, HCOULD_PREFIX, sizeof(HCOULD_PREFIX) - 1) == 0) 
	{
	 //H_APP_AtkData_Handle(ESP_Buf);
	}
	//匹配到AI消息
	else if (strncmp((const char *)ESP_Buf, HAGENT_PREFIX, sizeof(HAGENT_PREFIX) - 1) == 0) 
	{
	
	}

}

//////////////////////////外部调用//////////////////////////////

//ESP模块初始化
void H_DRV_ESP_Init()
{
	//使能STA模式,以连接路由器的AP
	ESP_Transmit("AT+CWMODE=1\r\n");
	//延时等待响应(丢返回数据)
	HAL_Delay(100);
	//连接路由器的AP,以访问互联网
	ESP_Transmit("AT+CWJAP=\"9607a\",\"960796079607\"\r\n");
	HAL_Delay(2000);
	//开启多连接
//	ESP_Transmit("AT+CIPMUX=1\r\n");
//	HAL_Delay(100);
  // 连接原子云服务器(透传无法多设备连接)
//  ESP_Transmit("AT+ATKCLDSTA=\"80753746375417418498\",\"12345678\"\r\n");
}



//ESP数据接收处理
void H_DRV_ESP_Receive_Handle()
{
	//复制一份数据,保障安全性
	memcpy(ESP_Buf, uart3RxBuffer, sizeof(uart3RxBuffer));
	
//	Debug("%s",uart3RxBuffer);
	
	//启动检测
	Infor_Classify();
	
	//数据处理完成,重启DMA
	HAL_UARTEx_ReceiveToIdle_DMA(&huart3,uart3RxBuffer,sizeof(uart3RxBuffer) - 1);
}

