/*
 * @Author: HDDDDD 16808383+mrgoldend@user.noreply.gitee.com
 * @Date: 2026-09-05 20:38:26
 * @LastEditors: HDDDDD 16808383+mrgoldend@user.noreply.gitee.com
 * @LastEditTime: 2026-09-11 20:21:38
 * @FilePath: \Cloud\CODE\HHTTPS\HHTTPS.h
 * @Description: 这是默认设置,请设置`customMade`, 打开koroFileHeader查看配置 进行设置: https://github.com/OBKoro1/koro1FileHeader/wiki/%E9%85%8D%E7%BD%AE
 */
#ifndef __HHTTPS_H__
#define __HHTTPS_H__


#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_event.h"
#include "esp_http_client.h"
#include "cJSON.h"
#include "esp_crt_bundle.h"
#include "esp_websocket_client.h"

void H_HTTPS_Send_ChatRequest(char* question);

esp_err_t H_HTTPS_Send_Cloud(char* dust, char* temp, char* humi, char* fan, char* user_msg, char* ai_reply);

// 云平台自检测试: 同步NTP时间后, 上电发送一段测试字符串给明道云
// @return ESP_OK=上传成功, 其它=失败
esp_err_t H_CloudTest(void);

// 云平台上报任务: 消费 Data_Chat.CloudUploadPending 标志, 在独立上下文中上报
// 说明: AI的HTTP事件回调内不可直接发起HTTPS请求, 必须由本任务完成
void H_Cloud_Upload_Task(void *arg);

// 同步NTP时间, 指定等待超时(ms); 0=默认15s
// @return true=时间有效(>=2025年), false=同步失败
bool H_HTTPS_Sync_Time_Timeout(uint32_t timeout_ms);

// 同步NTP时间(默认等待15s), 供上电初始化使用
// @return true=时间有效, false=同步失败
bool H_HTTPS_Sync_Time(void);

// 豆包流式语音识别(ASR)
void H_ASR_Start(void);                            // 建连+发配置包

void H_ASR_Send_Audio(const uint8_t *pcm, size_t len);  // 推一段音频(自动150ms拆包)

void H_ASR_Stop(void);                             // 发末包+关闭连接

bool H_ASR_IsConnected(void);                      // 查询ASR会话是否已连接

#endif
