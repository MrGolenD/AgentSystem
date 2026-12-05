#include "H_MID_Debug.h"




#define BUZZER_Pin GPIO_PIN_8
#define BUZZER_GPIO_Port GPIOB
#define RUN_LED_Pin GPIO_PIN_13
#define RUN_LED_GPIO_Port GPIOC

//亮起,响起时间
int Led_Time_Count = 0;
int Buzzer_Time_Count = 0;


/**
 * @brief 软件定时器,间隔1ms
 * @note 适用于轮巡
 * @param 无
 * @return 无
 */
void SoftWareTimer(void)
{
	if(Led_Time_Count > 0)
	{
		if(--Led_Time_Count == 0)
		{
			HAL_GPIO_WritePin(RUN_LED_GPIO_Port,RUN_LED_Pin,GPIO_PIN_SET);
		}
	}

	if(Buzzer_Time_Count > 0)
	{
		if(--Buzzer_Time_Count == 0)
		{
			HAL_GPIO_WritePin(BUZZER_GPIO_Port,BUZZER_Pin,GPIO_PIN_RESET);
		}
	}
}

/**
 * @brief 软件控制led亮起时间 
 * @note 适用于轮巡
 * @param int time 时间参数
 * @return 无
 */
void Led_Timer(int time)
{
    HAL_GPIO_WritePin(RUN_LED_GPIO_Port,RUN_LED_Pin,GPIO_PIN_RESET);
    Led_Time_Count = time;
}

/**
 * @brief 软件控制buzzer响起时间 
 * @note 适用于轮巡
 * @param int time 时间参数
 * @return 无
 */
void Buzzer_Timer(int time)
{
    HAL_GPIO_WritePin(BUZZER_GPIO_Port,BUZZER_Pin,GPIO_PIN_SET);
    Buzzer_Time_Count = time;
}

// 格式化输出的调试函数
void Debug(char *p,...)   // 与 printf  一摸一样的功能 
{
	// 格式化可变变量字符串缓存
	static char  FormatBuf[128];
  //	while(is_sended == 1){}
	/*  格式化数据  */
	va_list ap;
	va_start(ap,p);
	vsprintf(FormatBuf,p,ap);
	va_end(ap);	
	
//  编译控制	
#ifdef DEBUG_EN    
    
	//  信息输出接口
	//HAL_UART_Transmit_DMA(&huart1,(uint8_t *)FormatBuf,strlen(FormatBuf));
	H_BSP_UART1_Block_Transmit((uint8_t *)FormatBuf,strlen(FormatBuf));
	

#endif	 
}


//保存1us内的计数值
uint32_t us_period;
//保存1ms内的计数值
uint32_t ms_period;
//用于保存us级延时的数据
uint32_t delay_us_val_begin;
uint32_t delay_us_val_end;
//用于保存ms级延时的数据
uint32_t delay_ms_val_begin;
uint32_t delay_ms_val_end;

/*@brief  用于初始化DWT外设
* @param  uint32_t freq:传入系统主频(Hz)
* @return 无
*/
void H_MID_DWT_Init(uint32_t freq)
{
    //使能DWT外设,置DEMCR寄存器的TRCENA位为1
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    //清空CYCCNT
    DWT->CYCCNT = 0;
    //写DWTCR寄存器的CYCCNTTENA位为1,启动CYCCNT计数
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    
    //计算系统时钟周期,以算出1us和1ms里的DWT增加的值
    uint32_t sys_clk_freq = freq;
    us_period = sys_clk_freq * 0.000001;
    ms_period = sys_clk_freq * 0.001;
}

/*@brief  使用DWT微秒级延时
* @param  uint32_t time_us:微秒数
* @return 无
*/
void H_MID_DWT_Delay_us(uint32_t time_us)
{
    delay_us_val_begin = DWT->CYCCNT;
    delay_us_val_end = delay_us_val_begin + (time_us * us_period);
    while(DWT->CYCCNT < delay_us_val_end){__NOP();}
}

