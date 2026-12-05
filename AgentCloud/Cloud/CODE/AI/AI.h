#ifndef __AI_H__
#define __AI_H__


#include "freeRTOS/FreeRTOS.h"
#include "esp_log.h" 
#include "cJSON.h"

typedef enum
{
  AI_IDLE = 0,
  AI_Data_Recving,
  AI_Data_Handling,
}H_AI_Statu_T;

typedef struct
{
  H_AI_Statu_T statu;
  //数据缓冲区(AI回复流式接收, 200汉字回复+JSON包装<1KB, 2048足够)
  char data_buffer[2048];
  //数据长度
  uint16_t data_len;
  //结果缓冲区
  char result_buffer[1024];
}H_AI_SM_T;

void H_AI_Data_SM(char* data,uint16_t len);

void H_AI_Chat_Task(char* dat);

extern H_AI_SM_T AI_SM;

#endif
