#include "AI.h"
#include "HHTTPS.h"
#include "Uart.h"
#include "Data.h"
#include "Debug.h"

extern H_Data_Chat_T Data_Chat;

static const char *TAG = "AI";

H_AI_SM_T AI_SM = {
  .statu = AI_IDLE,
  .data_buffer = {0},
  .data_len = 0,
  .result_buffer = {0},
};


//AI接收数据拼接
void Data_Assemble(char* data,uint16_t len)
{
  if(data == NULL || len == 0)
  {
    return;
  }
  // 防止缓冲区溢出
  if((AI_SM.data_len + len) >= sizeof(AI_SM.data_buffer))
  {
    ESP_LOGE(TAG,"BUFFER OVERFLOW");
    return;
  }
  // 追加数据
  memcpy(&AI_SM.data_buffer[AI_SM.data_len],data,len);
  AI_SM.data_len += len;
  // 字符串结束符
  AI_SM.data_buffer[AI_SM.data_len] = '\0';

}

//AI回答结果截取 采用json安全截取方案
void Result_Parse(void)
{
  cJSON *root = cJSON_Parse(AI_SM.data_buffer);
  if(root == NULL)
  {
      ESP_LOGE(TAG,"JSON PARSE FAIL");
      //解析失败必须清空，否则残留数据会拼进下一次响应，导致后续全部解析失败
      memset(AI_SM.data_buffer, 0, sizeof(AI_SM.data_buffer));
      AI_SM.data_len = 0;
      AI_SM.statu = AI_IDLE;
      return;
  }
  // choices
  cJSON *choices = cJSON_GetObjectItem(root,"choices");
  // choices[0]
  cJSON *item = (choices) ? cJSON_GetArrayItem(choices,0) : NULL;
  // message
  cJSON *message = (item) ? cJSON_GetObjectItem(item,"message") : NULL;
  // content
  cJSON *content = (message) ? cJSON_GetObjectItem(message,"content") : NULL;
  if(cJSON_IsString(content))
  {
    strncpy(AI_SM.result_buffer,content->valuestring,sizeof(AI_SM.result_buffer)-1);
    AI_SM.result_buffer[sizeof(AI_SM.result_buffer)-1] = '\0';
    //完成数据截取,对截取数据处理
    // //测试*** 
    // H_UART1_Send(AI_SM.result_buffer,strlen(AI_SM.result_buffer));
    // //***
    H_Data_Handle(AiData, AI_SM.result_buffer, strlen(AI_SM.result_buffer));
  }
  cJSON_Delete(root);

  // 清空缓存
  memset(AI_SM.data_buffer,0,sizeof(AI_SM.data_buffer));
  AI_SM.data_len = 0;
  memset(AI_SM.result_buffer,0,sizeof(AI_SM.result_buffer));

  // 重置状态机
  AI_SM.statu = AI_IDLE;
}

// AI数据处理状态机
void H_AI_Data_SM(char* data,uint16_t len)
{
  if(AI_SM.statu == AI_IDLE)
  {
    //空闲态切换为数据接收态
    AI_SM.statu = AI_Data_Recving;
  }
  if(AI_SM.statu == AI_Data_Recving)
  {
    //拼接分段接收到的数据
    Data_Assemble(data,len);
  }
  if(AI_SM.statu == AI_Data_Handling)
  {
    //截取目标数据
    Result_Parse();
    
    // //测试***
    // uint64_t task_time = H_Debug_Timer(1, 1);
    // H_Debug("AI Chat Task Time: %llu ms\n", task_time);
    // //***
  }
  
  //H_UART1_Send(data, len);
}


// AI聊天任务
void H_AI_Chat_Task(char* dat)
{
  //测试***
  H_Debug_Timer(0,1);
  //***

  // ESP_LOGI(TAG,"Start AI Chat");
  //开启对话
  Data_Chat.is_IDLE=1;
  H_HTTPS_Send_ChatRequest(dat);
}

// 提示词拼接
//你现在叫做小豆,是智能家居系统总控,需分析传感器给出建议并回复用户,尽量简洁作答,在你的回复中[FAN_SPEED]:"0到3500RPM"为控制风扇转速,[BROADCAST]:"xxx"为用户看到的消息,不允许在其它地方出现任何字符,特殊字符均采样英文字符,VOC值为0到100,[SENSOR_DATA]"VOC:32PPM,室温:20度,湿度:55%RH,风扇:500RPM",[USER_MESSAGE]:"你好啊,你叫什么名字"
//输入
//[USER_MESSAGE]
//[SENSOR_DATA]
//输出
//[FAN_SPEED]
//[BROADCAST]
//结束符号
//;;;
/*
你是"小豆",智能家居系统总控,分析传感器数据并简洁回复用户,仅允许输出以下两类控制信息:
[FAN_SPEED]:风扇转速,范围0~3500RPM
[BROADCAST]:用户可见消息
除上述内容外不得输出任何字符,特殊字符均使用英文字符,VOC范围0~100
[SENSOR_DATA]:"VOC:32PPM,室温:20度,湿度:55%RH,风扇:500RPM"
[USER_MESSAGE]:"你好啊,你叫什么名字"
*/