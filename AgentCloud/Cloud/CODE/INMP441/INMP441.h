#ifndef __INMP441_H__
#define __INMP441_H__

/*
 * INMP441 - I2S数字麦克风采集驱动(乒乓块缓冲版)
 * ------------------------------------------------------------------
 * 接线(ESP32-C3 Super Mini):
 *   SCK -> GPIO4, WS -> GPIO3, SD -> GPIO1
 *   L/R -> GND(左声道), VCC -> 3V3, GND -> GND
 *
 * 数据流(为流式ASR设计):
 *   INMP441(16bit有效/32bit槽) -> I2S Philips stereo(64xFs)
 *     -> 采集任务右移16位提取PCM16
 *     -> 乒乓块缓冲(2块 x 300ms = 0.6秒/19.2KB, 满块覆盖最旧)
 *     -> 上层 GetBlock/ReleaseBlock 按块取用(300ms一帧喂ASR)
 *
 * 使用流程(对接豆包流式ASR):
 *   1. H_INMP441_Init()            上电初始化一次
 *   2. H_INMP441_Flush()           会话开始前丢弃旧数据
 *   3. is_inmp_open = 1            开始采集
 *   4. 循环: H_INMP441_GetBlock() -> 发送该块(9600字节) ->
 *            H_INMP441_ReleaseBlock()
 *   5. is_inmp_open = 0            结束采集
 * ------------------------------------------------------------------
 */

#include <stdint.h>
#include <stddef.h>
#include "esp_err.h"
#include "driver/gpio.h"

#ifdef __cplusplus
extern "C" {
#endif

// 引脚分配(与模组硬接线一致)
#define INMP441_BCLK_GPIO_DEF   GPIO_NUM_4  // SCK
#define INMP441_WS_GPIO_DEF     GPIO_NUM_3  // WS
#define INMP441_DIN_GPIO_DEF    GPIO_NUM_1  // SD

// 采样率(中文ASR标配16kHz)
#define INMP441_SAMPLE_RATE_HZ  16000

// 采集开关标志: 1=开启采集, 0=停止采集(数据被丢弃)
extern volatile uint8_t is_inmp_open;

// 丢块计数(乒乓缓冲满时被覆盖的块数, 观察网络健康度)
extern volatile uint32_t is_inmp_drop_cnt;

// 初始化I2S主机RX + 启动采集任务(幂等)
esp_err_t H_INMP441_Init(void);

// 获取一个就绪数据块(非阻塞, 零拷贝)
// 返回块内样本数(4800, 即300ms), 0=暂无就绪块
// 注意: 读完必须调用 H_INMP441_ReleaseBlock() 释放, 不能长期持有
int H_INMP441_GetBlock(const int16_t **block);

// 释放当前块(读完一块后调用)
void H_INMP441_ReleaseBlock(void);

// 查询当前就绪块数(0~3)
int H_INMP441_ReadyCount(void);

// 清空所有就绪块(丢弃未消费数据, 建议is_inmp_open=0时调用)
void H_INMP441_Flush(void);


//ASR任务开关: 1=运行ASR会话(采集+推流), 0=停止
extern volatile uint8_t is_ASR_Run;

//ASR正式任务: 主循环内10ms调用, 由is_ASR_Run控制会话启停
void H_INMP_ASR_Task(void);

#ifdef __cplusplus
}
#endif

#endif /* __INMP441_H__ */
