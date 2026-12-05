/*
 * @Author: HDDDDD 16808383+mrgoldend@user.noreply.gitee.com
 * @Date: 2026-09-05 20:19:26
 * @LastEditors: HDDDDD 16808383+mrgoldend@user.noreply.gitee.com
 * @LastEditTime: 2026-09-14 19:39:48
 * @FilePath: \MDK-ARMd:\VsCodeProject\AgentSystem\AgentCtrl\AgentCtrl\H_APP\H_APP_Cloud.h
 * @Description: 这是默认设置,请设置`customMade`, 打开koroFileHeader查看配置 进行设置: https://github.com/OBKoro1/koro1FileHeader/wiki/%E9%85%8D%E7%BD%AE
 */
#ifndef __H_APP_CLOUD_H__
#define __H_APP_CLOUD_H__


#include "cmsis_os.h"
#include "H_DRV_HMI.h"


typedef enum
{
	Online =0,
	Offline,
}H_APP_CloudSta_T;

typedef enum
{
  HMI_WIFI_STA=0,
  // HMI_Menu_Roll,
  HMI_ASR_rslt,
  HMI_User_Roll,
  HMI_AI_Roll,
  HMI_Time,
  HMI_Dust,
  HMI_tem,
  HMI_humi,
  HMI_fan,
  HMI_ASR_Sta,
}H_APP_HMI_TypeDef;


typedef struct
{
	H_APP_HMI_TypeDef type;
	uint8_t* Msg;
	float value;
}H_APP_CloudData_T;

typedef struct
{
  uint8_t Run_sec;
  uint8_t Run_min;
  uint8_t Run_hour;
}H_APP_CloudRunTime_T;

void H_APP_CloudSta_Dete();
void H_APP_CloudUpdate_Task();

void H_APP_Cloud_Data_Handle(uint8_t* Data);

void H_APP_CloudTime_Update();


#endif
