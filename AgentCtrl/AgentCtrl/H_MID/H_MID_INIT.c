#include "H_MID_INIT.h"



//系统板层初始化
void H_MID_SysMCU_Init()
{
	H_BSP_TIM_Init();
	H_DRV_AHT20_Init();
	H_DRV_BLE_Init();
	// H_DRV_Broadcast_Init();
}

//系统应用层初始化
void H_MID_SsyAPP_Init()
{
  	Debug("Agent OK\r\n");
		//串口接收初始化等ESP初始化完成再进行,若未连接初始化需等待3秒
		H_BSP_UART_INIT();

	
}



