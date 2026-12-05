#include "H_APP_Cloud.h"
#include "H_DRV_VOC.h"
#include "H_DRV_AHT20.h"
#include "H_DRV_FAN.h"
#include "H_MID_Debug.h"
#include <stdint.h>


#define BLE_STA_Pin GPIO_PIN_6
#define BLE_STA_GPIO_Port GPIOA

extern osMessageQueueId_t HMI_Data_QueueHandle;


//两次状态记录,用于状态检测
static H_APP_CloudSta_T last_statu = Offline;
static H_APP_CloudSta_T now_statu = Offline;

//临时ASR缓冲,用于存储断续消息
uint8_t AsrTemp[128];
//记录上次ASR状态,用于判断新一次识别开始
static float last_asr_sta = 0.0f;
//用户对话存储
uint8_t Cloud_Asr_rslt[512];
uint8_t Cloud_User_Msg[512];
uint8_t Cloud_AI_Data[512];
//时间更新
uint8_t Cloud_Time[16];
//云数据结构体数组(数组下标即H_DRV_HMI_TypeDef枚举值,方便统一处理)
H_APP_CloudData_T CloudData[10] = {
  {HMI_WIFI_STA,NULL,(float)Offline},
  {HMI_ASR_rslt,Cloud_Asr_rslt,0},
  {HMI_User_Roll,Cloud_User_Msg,0},
  {HMI_AI_Roll,Cloud_AI_Data,0},
  {HMI_Time,Cloud_Time,0},
  {HMI_Dust,NULL,0.0f},
  {HMI_tem,NULL,0.0f},
  {HMI_humi,NULL,0.0f},
  {HMI_fan,NULL,0.0f},
  {HMI_ASR_Sta,NULL,0.0f},
};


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
	// 清空目标内存
	memset(dest, 0, max_len);
	// 拷贝内容到目标内存
	memcpy(dest, (uint8_t*)start, len);
	return 1;
}
// 提取的是浮点值
static uint8_t Parse_Key_Float(float *dest, const char *src, const char *key, uint16_t max_len)
{
    if(dest == NULL || src == NULL || key == NULL || max_len < 2){return 0;}
    char *start = strstr(src, key);
    if(start == NULL)return 0;
    //匹配 :"
    start = strstr(start, ":\"");
    if(start == NULL)return 0;
    start += 2; //跳过 :"
    char *end = strstr(start, "\"");
    if(end == NULL)return 0;
    uint16_t len = end - start;
    if(len >= max_len){len = max_len -1;}
    //临时缓冲区存放数字字符串
    char buf[64] = {0};
    if(len >= sizeof(buf)){len = sizeof(buf)-1;}
    memcpy(buf, start, len);
	//强制字符串结束
    buf[len] = '\0'; 
    //字符串转float
    *dest = (float)atof(buf);
    return 1;
}

// 云数据处理（解析 + 存储）
void H_APP_Cloud_Data_Handle(uint8_t* Data)
{

	//ASR识别中
	if(Parse_Key_Value(AsrTemp, (char*)Data, "[OnA]", sizeof(AsrTemp)))
	{
		//已拼接长度
		uint16_t cur_len = strlen((char*)Cloud_Asr_rslt);
		//剩余空间(留1字节给结束符)
		uint16_t free_len = sizeof(Cloud_Asr_rslt) - cur_len - 1;
		uint16_t chunk_len = strlen((char*)AsrTemp);
		if(chunk_len > free_len) chunk_len = free_len;
		//一段一段拼接到Cloud_Asr_rslt
		memcpy(&Cloud_Asr_rslt[cur_len], AsrTemp, chunk_len);
		Cloud_Asr_rslt[cur_len + chunk_len] = '\0';
		//ASR识别中的断续消息
		osMessageQueuePut(HMI_Data_QueueHandle, &CloudData[HMI_ASR_rslt], 0, 10);
	}
	if(Parse_Key_Float(&CloudData[HMI_ASR_Sta].value, (char*)Data, "[AsrSta]", sizeof(Cloud_Asr_rslt)))
	{
		//状态跳变为"正在听"表示新一次识别开始,清空上次拼接结果
		if(CloudData[HMI_ASR_Sta].value > 2.0f && CloudData[HMI_ASR_Sta].value < 3.0f
			&& !(last_asr_sta > 2.0f && last_asr_sta < 3.0f))
		{
			Cloud_Asr_rslt[0] = '\0';
		}
		last_asr_sta = CloudData[HMI_ASR_Sta].value;
		//消息入队,HMI接收慢,避免丢包
		osMessageQueuePut(HMI_Data_QueueHandle, &CloudData[HMI_ASR_Sta], 0, 10);
	}
	//ASR识别完成
	else if(Parse_Key_Value(Cloud_User_Msg, (char*)Data, "[OffA]", sizeof(Cloud_User_Msg)))
	{
		//蜂鸣器提示
		Buzzer_Timer(100);
		//识别完成,清空断续拼接缓冲
		Cloud_Asr_rslt[0] = '\0';
		//用户消息
		osMessageQueuePut(HMI_Data_QueueHandle, &CloudData[HMI_User_Roll], 0, 10);

	}
	//AI回复
	else if(Parse_Key_Value(Cloud_AI_Data, (char*)Data, "[BROADCAST]", sizeof(Cloud_AI_Data)))
	{
		//蜂鸣器提示
		Buzzer_Timer(100);
		//消息入队,HMI接收慢,避免丢包
		osMessageQueuePut(HMI_Data_QueueHandle, &CloudData[HMI_AI_Roll], 0, 10);
		//播报数据
		H_DRV_Broadcast_Speak(Cloud_AI_Data);
	}
	// //用户消息
	// else if(Parse_Key_Value(Cloud_User_Msg, (char*)Data, "[USER_MESSAGE]", sizeof(Cloud_User_Msg)))
	// {
	// 	//消息入队,HMI接收慢,避免丢包
	// 	osMessageQueuePut(HMI_Data_QueueHandle, &CloudData[HMI_User_Roll], 0, 10);
	// }
	//风扇转速设置
	if(Parse_Key_Float(&CloudData[HMI_fan].value, (char*)Data, "[FAN_SPEED]", sizeof(Cloud_AI_Data)))
	{
		//消息入队,HMI接收慢,避免丢包
		osMessageQueuePut(HMI_Data_QueueHandle, &CloudData[HMI_fan], 0, 10);
		//更新风扇转速
		H_DRV_FAN_Set(CloudData[HMI_fan].value);
	}

}

//云数据上报（定时任务调用）
void H_APP_CloudUpdate_Task()
{
	//VOC数据接收(ppb)
	CloudData[HMI_Dust].value = VOC_Data.ppb;
	//温湿度数据接收
	CloudData[HMI_tem].value = AHT20_Data.temperature;
	CloudData[HMI_humi].value = AHT20_Data.humidity;

	//一条一条,一件一件处理
	if(VOC_Data.ppb>1.0f)
	{
		osMessageQueuePut(HMI_Data_QueueHandle, &CloudData[HMI_Dust], 0, 10);
	}
	osMessageQueuePut(HMI_Data_QueueHandle, &CloudData[HMI_tem], 0, 10);
	osMessageQueuePut(HMI_Data_QueueHandle, &CloudData[HMI_humi], 0, 10);
	osMessageQueuePut(HMI_Data_QueueHandle, &CloudData[HMI_fan], 0, 10);

	// //无长文本直接传NULL
	// H_DRV_HMI_Send_String(NULL,CloudData.dust,HMI_Dust);
	// H_DRV_HMI_Send_String(NULL,CloudData.temperature,HMI_tem);
	// H_DRV_HMI_Send_String(NULL,CloudData.humidity,HMI_humi);
	// H_DRV_HMI_Send_String(NULL,CloudData.fan_speed,HMI_fan);

}

//连接状态检测
void H_APP_CloudSta_Dete()
{
	//读取状态
	if(HAL_GPIO_ReadPin(BLE_STA_GPIO_Port,BLE_STA_Pin)==GPIO_PIN_RESET)
	{
		now_statu = Online;

	}
	else if(HAL_GPIO_ReadPin(BLE_STA_GPIO_Port,BLE_STA_Pin)==GPIO_PIN_SET)
	{
		now_statu = Offline;
	}
	//状态变化才更新发送
	if(last_statu != now_statu)
	{
		last_statu = now_statu;
		//状态更新
		CloudData[HMI_WIFI_STA].value = (float)now_statu;
		//状态发送
		osMessageQueuePut(HMI_Data_QueueHandle, &CloudData[HMI_WIFI_STA], 0, 10);
		// H_DRV_HMI_Send_String(NULL, CloudData.statu, HMI_WIFI_STA);
	}
}

//运行时分秒
static H_APP_CloudRunTime_T RunTime;
//总分钟数,用于VOC长时间升温补偿
uint32_t AllMin=0;

//时间更新
void H_APP_CloudTime_Update()
{
	//函数内安全处理
	RunTime.Run_sec++;
	if(RunTime.Run_sec>=60)
	{
		RunTime.Run_sec=0;
		RunTime.Run_min++;
		AllMin++;
		if(RunTime.Run_min>=60)
		{
			RunTime.Run_min=0;
			RunTime.Run_hour++;
		}
	}
	//时间格式化
	sprintf((char*)Cloud_Time,"%02d:%02d:%02d",RunTime.Run_hour,RunTime.Run_min,RunTime.Run_sec);
	//时间发送
	osMessageQueuePut(HMI_Data_QueueHandle, &CloudData[HMI_Time], 0, 10);
}
