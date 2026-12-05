/*
 * @Author: HDDDDD 16808383+mrgoldend@user.noreply.gitee.com
 * @Date: 2026-08-21 17:21:36
 * @LastEditors: HDDDDD 16808383+mrgoldend@user.noreply.gitee.com
 * @LastEditTime: 2026-09-11 22:05:59
 * @FilePath: \Cloud\CODE\Data\Data.h
 * @Description: 这是默认设置,请设置`customMade`, 打开koroFileHeader查看配置 进行设置: https://github.com/OBKoro1/koro1FileHeader/wiki/%E9%85%8D%E7%BD%AE
 */
#ifndef __DATA_H__
#define __DATA_H__

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

typedef enum
{
  UserData = 0,
  AiData,
}H_Data_Type_T;

typedef struct
{
  //是否处于未发送消息状态
  volatile bool is_IDLE;
  //云平台上报请求标志: AI事件回调内只置位, 由独立任务(CloudUp)消费
  //原因: HTTP事件回调内部不可再发起HTTPS请求(esp-tls资源冲突+回调栈不足)
  volatile uint8_t CloudUploadPending;
  char UserMsg[512];
  char AiRecv[1024];
  char dust[16];
  char temp[16];
  char humi[16];
  char fan[16];
}H_Data_Chat_T;

void H_Data_ContectConv(char* user_msg);

void H_Data_Handle(H_Data_Type_T type, char* data, uint16_t len);

#endif
