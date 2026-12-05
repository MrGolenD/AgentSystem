#include "H_BSP_TIM.h"



//定时器初始化
void H_BSP_TIM_Init()
{
	HAL_TIM_PWM_Start(&htim2,TIM_CHANNEL_1);
	__HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, 0);
}






