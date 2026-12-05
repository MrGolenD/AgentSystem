#include "H_DRV_HMI.h"
#include "H_DRV_FAN.h"
#include "H_DRV_BLE04.h"

#include <stdarg.h>		  //  标准头文件
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

extern osMessageQueueId_t HMI_Sensor_QueueHandle;
extern osMessageQueueId_t HMI_Data_QueueHandle;

extern UART_HandleTypeDef huart1;
extern uint8_t uart1RxBuffer[256];
extern osSemaphoreId_t HMI_SendHandle;

uint8_t HMI_MSG[256];

// 工具函数：从 src 中提取 [key]:"content" 里的 content 到 dest
static uint8_t Parse_Key_Value(uint8_t *dest, const char *src, const char *key, uint16_t max_len)
{
	char *start = strstr((char*)src, key);
	if(start == NULL) return 0;
	// 找到冒号后的双引号 "
	start = strstr(start, ":\"");
	if(start == NULL) return 0;
	start += 2; // 跳过 :"
	// 找到结束的双引号 "
	char *end = strstr(start, "\"");
	if(end == NULL) return 0;
	// 计算长度并拷贝
	uint16_t len = end - start;
	if(len > max_len - 1) len = max_len - 1;
	memset(dest, 0, max_len);
	memcpy(dest, (uint8_t*)start, len);
	return 1;
}

//向HMI发送数据 类printf
void HMI_Transmit(char *p,...)
{
	//等待DMA上次发送完成,避免数据冲突,阻塞20ms
	xSemaphoreTake(HMI_SendHandle,20);
	// 格式化可变变量字符串缓存
	static char  FormatBuf[512];
	/*  格式化数据  */
	va_list ap;
	va_start(ap,p);
	vsprintf(FormatBuf,p,ap);
	va_end(ap);	
	H_BSP_UART1_DMA_Transmit((uint8_t *)FormatBuf,strlen(FormatBuf));
	//延时等待HMI处理
	//osDelay(100);
}

//HMI发送字符串到指定位置
void H_DRV_HMI_Send_String(uint8_t*p,float value,H_APP_HMI_TypeDef type)
{
	uint8_t temp_wifi_sta;
	switch(type)
	{
		case HMI_WIFI_STA:
			if(value>0){temp_wifi_sta=1;}
			else{temp_wifi_sta=0;}
			HMI_Transmit("main.wifi_sta.val=%d\xff\xff\xff",temp_wifi_sta);
			osDelay(10);
			break;
		// case HMI_Menu_Roll:
		// HMI_Transmit("main.welcome.txt=\"%s\"\xff\xff\xff",p);
		// break;
		case HMI_ASR_rslt:
			HMI_Transmit("ASR.asr_rslt.txt=\"%s\"\xff\xff\xff",p);
			osDelay(10);
			break;
		case HMI_User_Roll:
			HMI_Transmit("ASR.sta.txt=\"识别完成\"\xff\xff\xff");
			osDelay(10);
			HMI_Transmit("ASR.tip.txt=\"请手动返回主界面\"\xff\xff\xff");
			osDelay(10);
			HMI_Transmit("ASR.asr_rslt.txt=\"%s\"\xff\xff\xff",p);
			osDelay(10);
			HMI_Transmit("user_contect.user.txt=\"%s\"\xff\xff\xff",p);
			osDelay(10);
			HMI_Transmit("user_contect.is_NewMsg.val=1\xff\xff\xff");
			break;
		case HMI_AI_Roll:
			HMI_Transmit("user_contect.AI.txt=\"%s\"\xff\xff\xff",p);
			osDelay(10);
			HMI_Transmit("user_contect.is_NewMsg.val=1\xff\xff\xff");
			osDelay(10);
			H_DRV_Broadcast_Speak(p);
			break;
		case HMI_Time:
			HMI_Transmit("main.clock.txt=\"%s\"\xff\xff\xff",p);
			osDelay(10);
			break;

		//同时将采集到的数据BLE发送给ESP32
		case HMI_Dust:
			//VOC数据(ppb),测量范围0~99999ppb,超出范围视为无效数据
			if(value<100000.0f)
			{
				HMI_Transmit("sensor.dust.txt=\"%.1f\"\xff\xff\xff",value);
				BLE_Transmit("dust:\"%.1f\",",value);
				osDelay(10);
			}
			break;
		case HMI_tem:
			HMI_Transmit("sensor.temperature.txt=\"%.2f\"\xff\xff\xff",value);
			BLE_Transmit("temp:\"%.2f\",",value);
			osDelay(10);
			break;
		case HMI_humi:
			HMI_Transmit("sensor.humidity.txt=\"%.2f\"\xff\xff\xff",value);
			BLE_Transmit("humi:\"%.2f\",",value);
			osDelay(10);
			break;
		case HMI_fan:
			HMI_Transmit("sensor.fan_speed.txt=\"%d\"\xff\xff\xff",(uint16_t)value);
			//BLE发送末尾以;;;结束
			BLE_Transmit("fan:\"%.2f\";;;",value);
			osDelay(10);
			break;
		case HMI_ASR_Sta:
			if(value>0.0f&&value<2.0f)
			{
				HMI_Transmit("page 5\xff\xff\xff");
				osDelay(10);
			}
			else if(value>2.0f&&value<3.0f)
			{
				HMI_Transmit("ASR.sta.txt=\"我正在听,你说\"\xff\xff\xff");
				osDelay(10);
				HMI_Transmit("ASR.tip.txt=\"松开按键完成识别\"\xff\xff\xff");
				osDelay(10);
			}
			else if(value>3.0f)
			{
				HMI_Transmit("ASR.sta.txt=\"识别失败\"\xff\xff\xff");
				osDelay(10);
				HMI_Transmit("ASR.tip.txt=\"稍后重试\"\xff\xff\xff");
				osDelay(10);
			}
			break;
		default:
			break;
	}
}

//从队列取数据发送HMI
void H_DRV_HMI_Send_Task()
{
	H_APP_CloudData_T Data;
	if(osMessageQueueGet(HMI_Data_QueueHandle, &Data, NULL, 0) == osOK)
	{
		H_DRV_HMI_Send_String(Data.Msg,Data.value,Data.type);
	}

}


//HMI接收处理
void H_DRV_HMI_Receive_Handle()
{
	// 处理音量设置
	if(Parse_Key_Value(HMI_MSG, (char*)uart1RxBuffer, "[volume]", sizeof(HMI_MSG)))
	{
		uint8_t vol = atoi((char*)HMI_MSG);
		H_DRV_BroadVoice_Set(vol);
	}
	// 处理风扇转速设置
	if(Parse_Key_Value(HMI_MSG, (char*)uart1RxBuffer, "[FAN_SPD]", sizeof(HMI_MSG)))
	{
		float fan = atof((char*)HMI_MSG);
		H_DRV_FAN_Set(fan);
	}

	//数据处理完成,重启DMA
	HAL_UARTEx_ReceiveToIdle_DMA(&huart1,uart1RxBuffer,sizeof(uart1RxBuffer) - 1);
}


