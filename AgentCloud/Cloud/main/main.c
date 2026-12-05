/*
 * @Author: HDDDDD 16808383+mrgoldend@user.noreply.gitee.com
 * @Date: 2026-09-05 16:04:40
 * @LastEditors: HDDDDD 16808383+mrgoldend@user.noreply.gitee.com
 * @LastEditTime: 2026-09-14 19:38:59
 * @FilePath: \Cloud\main\main.c
 * @Description: 这是默认设置,请设置`customMade`, 打开koroFileHeader查看配置 进行设置: https://github.com/OBKoro1/koro1FileHeader/wiki/%E9%85%8D%E7%BD%AE
 */
#include "main.h"
#include "Wifi.h"
#include "Uart.h"
#include "Debug.h"
#include "BLE.h"
#include "INMP441.h"
#include "HHTTPS.h"

static H_TimeFlag_T time_ct;

void app_main(void)
{
  H_Wifi_NVS_Init();
  H_UART1_Init();
  LED_GPIO_Init();
  H_Debug_KeyInit();
  H_Debug("ESP OK\n");
  H_Wifi_Sta_Init();
  H_INMP441_Init();
  H_HTTPS_Sync_Time();
  H_BLE_Init();

  //创建云平台上报任务(独立栈/独立优先级)
  //栈 8192: TLS握手需要较大栈空间; 优先级3: 低于ASR/BLE, 避免抢占时间片
  xTaskCreate(H_Cloud_Upload_Task, "CloudUp", 8192, NULL, 3, NULL);

  //vTaskDelay(2000 / portTICK_PERIOD_MS); // 等待系统稳定

  while(1)
  {
    //1ms计时完成
    SoftWareTimer();
    //10ms计时完成
    if(++time_ct.time10ms>=10)
    {
      H_Uart_CallBack();

      H_INMP_ASR_Task();

      H_Debug_KeyHandle();

      time_ct.time10ms=0;
    }
    //1000ms计时完成
    if(++time_ct.time1000ms>=1000)
    {
      Led_Timer(100);
      time_ct.time1000ms=0;


    }
    vTaskDelay(1); //1ms最小轮询单位
  }
}
