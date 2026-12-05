/*
 * @Author: HDDDDD 16808383+mrgoldend@user.noreply.gitee.com
 * @Date: 2026-09-05 20:19:26
 * @LastEditors: HDDDDD 16808383+mrgoldend@user.noreply.gitee.com
 * @LastEditTime: 2026-09-14 20:12:05
 * @FilePath: \MDK-ARMd:\VsCodeProject\AgentSystem\AgentCtrl\AgentCtrl\H_DRV\H_DRV_FAN.c
 * @Description: 这是默认设置,请设置`customMade`, 打开koroFileHeader查看配置 进行设置: https://github.com/OBKoro1/koro1FileHeader/wiki/%E9%85%8D%E7%BD%AE
 */
#include "H_DRV_FAN.h"
#include "H_APP_Cloud.h"
#include "H_BSP_TIM.h"


extern H_APP_CloudData_T CloudData[10];


//风扇转速设置0-3500RPM
void H_DRV_FAN_Set(float RPM)
{
  uint16_t duty = 0;
  double fan = RPM;
  //风扇转速数据接收
	CloudData[HMI_fan].value = (float)RPM;
  //一次限位
  if(fan < 0) fan = 0;
  if(fan > 3500) fan = 3500;
  // 计算PWM空比
  if(fan==0)
    duty=0;
  else
    duty=(uint16_t)(fan/3.5*10-1);
  // 二次限位
  if(duty > 9999) duty = 9999;
  //duty 0-9999
  __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, duty);
}





