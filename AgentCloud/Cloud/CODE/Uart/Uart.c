#include "Uart.h"
#include "esp_timer.h"
#include "Data.h"
#include "Debug.h"

// 串口缓存
uint8_t uart1RxBuffer[512];
uint8_t uart1TxBuffer[512];

// 行缓冲：串口数据按"完整一行"累积后再转发，
// 避免中文/长消息在10ms轮询过程中被拆包导致乱码或AI请求失败
#define UART1_LINE_BUF_SIZE  1024
static uint8_t  uart1LineBuf[UART1_LINE_BUF_SIZE];
static uint16_t uart1LineLen = 0;
static uint32_t uart1LastRxMs = 0;   // 最近一次收到字节的时间(ms)

//UART1初始化 115200
void H_UART1_Init(void)
{
  uart_config_t uart1_config = {
    .baud_rate = 115200,
    .data_bits = UART_DATA_8_BITS,
    .parity = UART_PARITY_DISABLE,
    .stop_bits = UART_STOP_BITS_1,
    .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
    .rx_flow_ctrl_thresh = 122, // 这个参数在flow_ctrl为UART_HW_FLOWCTRL_DISABLE时没有意义
    .source_clk = UART_SCLK_APB
  };
  uart_param_config(UART_NUM_1, &uart1_config);
  //rts和cts引脚不使用
  uart_set_pin(UART_NUM_1, UART_TX_GPIO_PIN, UART_RX_GPIO_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
  uart_driver_install(UART_NUM_1, sizeof(uart1RxBuffer), sizeof(uart1TxBuffer), 20, NULL, 0);
}

//串口1原始发送
void H_UART1_Send(const void *data, size_t size)
{
  uart_write_bytes(UART_NUM_1, data, size);
}


//获取当前毫秒时间
static uint32_t Uart1_Get_Ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

//临时调试***

extern volatile uint8_t is_ASR_Run;

//串口命令匹配 1:开启测试 2:关闭测试 0:不匹配
uint8_t uart_strcmp()
{
    //uart1LineBuf 已按完整一行去首尾空白并以 '\0' 结尾，直接与 "start" 比较
    if(strcmp((char*)uart1LineBuf, "start") == 0)
    {
        return 1;
    }
    else if(strcmp((char*)uart1LineBuf, "stop") == 0)
    {
        return 2;
    }
    return 0;
}
//***

//处理一行完整的接收数据（去首尾空白后转发）
static void Uart1_Process_Line(void)
{
    uint16_t s = 0, e = uart1LineLen;

    //去掉首尾空白
    while(s < e && (uart1LineBuf[s] == ' ' || uart1LineBuf[s] == '\t')) s++;
    while(e > s && (uart1LineBuf[e-1] == ' ' || uart1LineBuf[e-1] == '\t')) e--;

    if(e <= s)
    {
        uart1LineLen = 0;   //空行直接丢弃
        return;
    }

    uart1LineBuf[e] = '\0';

    //上层调用
    //H_Data_ContectConv((char*)&uart1LineBuf[s]);
    if(uart_strcmp()==1)
    {
        is_ASR_Run=1;
    }
    else if(uart_strcmp()==2)
    {
        is_ASR_Run=2;
    }

    uart1LineLen = 0;
}

//串口接收：累积成完整一行后再转发，避免拆包
void H_Uart_CallBack()
{
    size_t avail;
    uint8_t tmp[128];

    uart_get_buffered_data_len(UART_NUM_1, &avail);

    //把驱动缓冲区的数据搬进行缓冲
    while(avail > 0)
    {
        size_t rd = (avail > sizeof(tmp)) ? sizeof(tmp) : avail;
        int n = uart_read_bytes(UART_NUM_1, tmp, rd, pdMS_TO_TICKS(10));
        if(n <= 0) break;
        uart1LastRxMs = Uart1_Get_Ms();

        for(int i = 0; i < n; i++)
        {
            uint8_t c = tmp[i];
            if(c == '\n')
            {
                //完整一行（\r已被忽略），立即转发；一次只处理一行
                Uart1_Process_Line();
                return;
            }
            else if(c != '\r')
            {
                if(uart1LineLen >= sizeof(uart1LineBuf) - 1)
                {
                    //行缓冲满，强制按一行转发
                    Uart1_Process_Line();
                    return;
                }
                uart1LineBuf[uart1LineLen++] = c;
            }
        }
        uart_get_buffered_data_len(UART_NUM_1, &avail);
    }

    //对不带换行结束符发送的工具：连续50ms无新数据视为一行结束
    if(uart1LineLen > 0 && (Uart1_Get_Ms() - uart1LastRxMs) >= 50)
    {
        Uart1_Process_Line();
    }
}