#include "Debug.h"


//亮起时间
static uint16_t Led_Time_Count = 0;

//LED GPIO引脚初始化
void LED_GPIO_Init(void)
{
    // 配置LED GPIO引脚为输出模式
    gpio_config_t RUN_LED_conf = {
        .intr_type = GPIO_INTR_DISABLE,  // 禁止中断
        .mode = GPIO_MODE_OUTPUT,        // 输出模式
        .pin_bit_mask = (1ULL << RUN_LED_GPIO_PIN), // 选择LED引脚
        .pull_down_en = GPIO_PULLDOWN_DISABLE, // 禁止下拉
        .pull_up_en = GPIO_PULLUP_DISABLE    // 禁止上拉
    };
    gpio_config(&RUN_LED_conf);
    
    // gpio_config_t PWR_LED_conf = {
    //     .intr_type = GPIO_INTR_DISABLE,  // 禁止中断
    //     .mode = GPIO_MODE_OUTPUT,        // 输出模式
    //     .pin_bit_mask = (1ULL << PWR_LED_GPIO_PIN), // 选择LED引脚
    //     .pull_down_en = GPIO_PULLDOWN_ENABLE, // 启动下拉
    //     .pull_up_en = GPIO_PULLUP_DISABLE    // 禁止上拉
    // };
    // gpio_config(&PWR_LED_conf);
}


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
			gpio_set_level(RUN_LED_GPIO_PIN,1); // 设置LED引脚电平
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
  gpio_set_level(RUN_LED_GPIO_PIN,0); // 设置LED引脚电平
  Led_Time_Count = time;
}


// 格式化输出的调试函数
void H_Debug(char *p,...)
{
	// 格式化可变变量字符串缓存
	static char  FormatBuf[128];
	/*  格式化数据  */
	va_list ap;
	va_start(ap,p);
	vsprintf(FormatBuf,p,ap);
	va_end(ap);	
	//串口1发送数据
  uart_write_bytes(UART_NUM_1, (uint8_t *)FormatBuf,strlen(FormatBuf));
}


/**
 * @brief 调试定时器管理 用于计算任务时间
 * @param sta 0:开始计时 1:结束计时
 * @param uint 0:us 1:ms 2:s
 * @return 任务用时，单位ms
 */
uint64_t H_Debug_Timer(bool sta,uint8_t uint)
{
  static uint64_t start_time = 0;
  static uint64_t end_time = 0;
  if(sta == 0)
  {
    start_time = esp_timer_get_time();
    return 0;
  }
  else
  {
    end_time = esp_timer_get_time();
    uint64_t task_time = end_time - start_time;
    start_time = 0;
    end_time = 0;
    switch(uint)
    {
      case 0: // us
        return task_time;
      case 1: // ms
        return task_time / 1000;
      case 2: // s
        return task_time / 1000000;
      default:
        return task_time;
    }
  }
  return 0;
}

//按键检测

//按键初始化
void H_Debug_KeyInit()
{
    // 配置按键GPIO引脚为输入模式: 单片机上拉, 低电平有效
    gpio_config_t KEY_conf = {
        .intr_type = GPIO_INTR_DISABLE,   // 禁止中断
        .mode = GPIO_MODE_INPUT,          // 输入模式
        .pin_bit_mask = (1ULL << KEY_GPIO_PIN), // 选择按键引脚
        .pull_down_en = GPIO_PULLDOWN_DISABLE,  // 禁止下拉
        .pull_up_en = GPIO_PULLUP_ENABLE        // 开启上拉(松开为高电平)
    };
    gpio_config(&KEY_conf);
}

//按键扫描: 消抖后返回按键事件
//返回值: 0=无按键, 1=短按(按下瞬间), 2=长按(H_Debug_KeyHandle中打印长按放开)
static uint8_t KeyScan()
{
    //连续电平计数: 每次调用(10ms)采样一次, 消抖
    static uint8_t  countFlag = 0;
    static uint8_t  keyEvent  = 0;

    //低电平有效: 按下读到0
    if(gpio_get_level(KEY_GPIO_PIN) == 0)
    {
        if(countFlag < 255) countFlag++;   // 计数, 防止溢出

        //连续两次(约20ms)确认按下
        if(countFlag == 2)
        {
            keyEvent = 1;                  // 短按
        }
        //按住达到长按阈值(约2s)
        else if(countFlag == KEY_LONG_PRESS_CNT)
        {
            keyEvent = 2;                  // 长按
        }
    }
    else
    {
        //松开: 上报长按释放事件(移植自STM32端 countFlag==100 -> 11/22)
        if(countFlag >= KEY_LONG_PRESS_CNT)
        {
            keyEvent = 3;                  // 长按释放
        }
        countFlag = 0;
    }

    return keyEvent;
}

#include "INMP441.h"
extern volatile uint8_t is_ASR_Run;

//按键处理
void H_Debug_KeyHandle()
{
    uint8_t key = KeyScan();

    switch(key)
    {
        case 1:  // 短按
            //H_Debug("key1 ok\n");

            //开始准备
            is_ASR_Run=1;
            break;

        case 2:  // 长按
            // H_Debug("key1 long\n");
            

            break;

        case 3:  // 长按释放, 复位事件
            // H_Debug("key1 long up\n");

            //结束说话
            is_ASR_Run=2;
            break;

        default:
            break;
    }
}


