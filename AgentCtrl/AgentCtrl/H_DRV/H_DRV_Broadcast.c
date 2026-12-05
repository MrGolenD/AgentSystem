#include "H_DRV_Broadcast.h"
#include <string.h>
#include <stdio.h>

#define SPK_STA_Pin GPIO_PIN_1
#define SPK_STA_GPIO_Port GPIOB
#define SPK_RST_Pin GPIO_PIN_13
#define SPK_RST_GPIO_Port GPIOB

// VTX316 帧头与命令
#define VTX_HEAD        0xFD
#define VTX_CMD_PLAY    0x01
// 手册：GB2312=0x00，GBK=0x01，UTF8=0x05
#define VTX_ENC_UTF8    0x05

// 应答码
#define VTX_ACK_INIT    0x4A
#define VTX_ACK_OK      0x41
#define VTX_ACK_FINISH  0x4F
#define VTX_ACK_ERR     0x45

/*
[m3]	女声“晓玲”
[m51]	男声“尹小坚"
[m52]	男声“易小强”
[m53]	女声“田蓓蓓”
[m54]	效果器“唐老鸭”
[m55]	女童声“小燕子”
[m56]	男童声“贝童”
[m57]	男童声“晓可”
*/

// 发音人 [m3]晓玲 + 语速s(1 至 30) +语调t()
#define VOICE_CONFIG  "[m53][s12][t6]"
//初始声音1 (0-10)
static char volume[] = "[V1]";
//发送缓冲区
static uint8_t send_frame[2048];
//广播状态
static uint8_t Broadcast_STA = 0;

//广播初始化
void H_DRV_Broadcast_Init()
{
    // 初始化广播状态
    Broadcast_STA = 0;
    // 等待1秒,确保广播模块初始化完成
    HAL_Delay(1000);
    HAL_GPIO_WritePin(SPK_RST_GPIO_Port, SPK_RST_Pin, GPIO_PIN_SET);
}

void H_DRV_Broadcast_Speak(uint8_t* msg)
{
    if(!msg) return;
    memset(send_frame, 0, sizeof(send_frame));
    //长度计算
    uint16_t len = strlen((char*)msg);
    if(len > 2000) len = 2000;
    // 数据长度 = 命令(1) + 编码(1) + 声音配置 + 文本(len)
    uint16_t data_len = 1 + 1 + strlen(VOICE_CONFIG)+strlen(volume) + len;
    
    send_frame[0] = VTX_HEAD;
    send_frame[1] = (data_len >> 8) & 0xFF;  // 长度高字节
    send_frame[2] = data_len & 0xFF;         // 长度低字节
    send_frame[3] = VTX_CMD_PLAY;
    send_frame[4] = VTX_ENC_UTF8;            // UTF-8 = 0x05

    // 写入发音人控制符 [m3]
    uint8_t *p = &send_frame[5];
    memcpy(p, VOICE_CONFIG, strlen(VOICE_CONFIG)); p += (strlen(VOICE_CONFIG));
    // 写入音量指令
    memcpy(p, volume, strlen(volume)); p += strlen(volume);
    // 写入文本
    memcpy(p, msg, len); p += len;
    // 发送
    H_BSP_UART6_DMA_Transmit(send_frame, p - send_frame);
}

// 音量设置 vol 0-10
void H_DRV_BroadVoice_Set(uint8_t vol)
{
    if(vol > 10) vol = 10;       // 限制范围
    sprintf(volume, "[v%d]", vol); 
    //正在播放则不播放提示音
    if(Broadcast_STA)
    {
        return; 
    }
    H_DRV_Broadcast_Speak((uint8_t*)"sound102"); 
}

// 广播状态检测
uint8_t H_DRV_BroadSTA_Dete()
{
    if(HAL_GPIO_ReadPin(SPK_STA_GPIO_Port, SPK_STA_Pin) == GPIO_PIN_RESET)
    {
        Broadcast_STA=0;
    }
    else
    {
        Broadcast_STA=1;
    }
		return Broadcast_STA;
}
