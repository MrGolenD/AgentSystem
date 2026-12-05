#include "H_APP_Task.h"

extern void HMI_Transmit(char *p,...);

uint8_t temp;

//调试任务调度
void Start_Debug_Task(void *argument)
{
	//任务计时
	static uint16_t time6000_ct;
	static uint16_t time1000_ct;
	static uint16_t time50_ct;
	
	// H_DRV_AHT20_Init();
  for(;;)
  {
		//软件定时器任务
		SoftWareTimer();
		
		//50ms触发
		if(++time50_ct==50)
		{
			H_APP_CloudSta_Dete();
			H_DRV_BroadSTA_Dete();
			time50_ct=0;
		}
		
		//1s触发
		if(++time1000_ct==1000)
		{		
			//时间更新
			H_APP_CloudTime_Update();

			//温湿度数据获取
			H_DRV_AHT20_Read();
			//VOC传感器读取
			H_DRV_VOC_Read();
			
			Led_Timer(100);
			//计时清零
			time1000_ct=0;
		}
		//6s触发
		if(++time6000_ct==6000)
		{
			//数据上报(避免BLE线程忙)
			H_APP_CloudUpdate_Task();
			
			//计时清零
			time6000_ct=0;		
		}

		//任务进入准备(任务调度频率)
    osDelay(1);
  }
}



//接收处理信号量
extern osSemaphoreId_t Uart3RcvHandle;
extern osSemaphoreId_t HMI_RcvHandle;

//BLE任务调度
void Start_BLE_Task(void *argument)
{
  for(;;)
  {	
	//检测信号量有数据则处理数据,不阻塞(可升级成消息队列,避免丢包)
	if(xSemaphoreTake(Uart3RcvHandle,0)==pdTRUE)
	{
		H_DRV_BLE_Receive_Handle();
		
	}
	if(xSemaphoreTake(HMI_RcvHandle,0)==pdTRUE)
	{
		H_DRV_HMI_Receive_Handle();
		
	}
	H_DRV_HMI_Send_Task();
		
    osDelay(1);
  }
}

