#ifndef __H_DRV_HMI_H__
#define __H_DRV_HMI_H__


#include "freertos.h"
#include "cmsis_os2.h"
#include "H_APP_Cloud.h"
#include "H_MID_Debug.h"
#include "H_BSP_UART.h"
#include "H_DRV_Broadcast.h"

void H_DRV_HMI_Send_Task();

void H_DRV_HMI_Receive_Handle();



#endif
