#include "INMP441.h"
#include "Debug.h"
#include "HHTTPS.h"
#include "BLE.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2s_std.h"

// 采集开关标志: 1=开启, 0=停止(数据被丢弃)
volatile uint8_t is_inmp_open = 0;

// 单次读取样本数: 1024样本(32bit)=4096字节, 16kHz下约64ms(含左右声道)
#define INMP441_I2S_READ_SAMPLES  1024

// ==================== 乒乓块缓冲(流式ASR) ====================
// 每块4800样本=300ms@16kHz, 2块乒乓共0.6秒缓冲(19.2KB)
// 块数从3减到2: 省出9.6KB静态内存给TLS握手用(实测TLS握手
// 需16KB连续内存, 3块时堆碎片化导致X509分配失败)
// 满块策略: 覆盖最旧块(读指针强制前进), 采集任务绝不阻塞
// 乒乓块 = 100ms(1600样本=3200B), 恰好等于一个ASR发送包
// 4块(400ms/12.8K): 进一步省heap给ASR连接用(网络好时无丢块)
#define INMP441_BLOCK_SAMPLES  1600          // 每块样本数 = 100ms
#define INMP441_BLOCK_NUM      4             // 块数, 总缓冲0.4秒(12.8KB)

#define INMP441_BLK_FREE   0                 // 空闲, 采集任务可写
#define INMP441_BLK_READY  1                 // 就绪, 上层可读

static int16_t s_blk_buf[INMP441_BLOCK_NUM][INMP441_BLOCK_SAMPLES];  // 28.8KB
static volatile uint8_t  s_blk_state[INMP441_BLOCK_NUM];  // 各块状态
static volatile uint8_t  s_blk_wr = 0;      // 写块索引(仅采集任务修改)
static volatile uint8_t  s_blk_rd = 0;      // 读块索引(仅上层修改)
static volatile uint16_t s_blk_wr_off = 0;   // 当前写块内偏移(样本数)

// 丢块计数(缓冲满被覆盖的块数), 观察网络健康度用
volatile uint32_t is_inmp_drop_cnt = 0;

// DMA读缓冲(静态全局, 避免动态分配风险)
static int32_t s_raw_buf[INMP441_I2S_READ_SAMPLES];   // 4096字节

static i2s_chan_handle_t s_i2s_rx = NULL;    // I2S RX通道句柄

// 采集任务: I2S DMA -> 16bit提取 -> 乒乓块缓冲
static void INMP441_Capture_Task(void *arg)
{
  (void)arg;

  // H_Debug("[INMP441] capture task started\n");

  for(;;)
  {
    size_t br = 0;
    esp_err_t ret = i2s_channel_read(s_i2s_rx, s_raw_buf, sizeof(s_raw_buf), &br, portMAX_DELAY);
    if(ret != ESP_OK || br == 0) continue;

    // 未开启采集: 丢弃本帧, 继续读保持I2S时钟运行
    if(!is_inmp_open) continue;

    // stereo模式: 数据排列 L0,R0,L1,R1,... 只取左声道(偶数索引, L/R=GND)
    // 模块输出16bit有效数据,左对齐在32bit槽位bit[31:16](实测验证:
    // >>8为满幅, >>16为正常音频包络), 右移16位提取
    size_t samples = br / 4;  // 总样本数(含左右声道)
    for(size_t i = 0; i < samples; i += 2)
    {
      int32_t s = s_raw_buf[i] >> 16;
      if(s > 32767)  s = 32767;
      if(s < -32768) s = -32768;
      s_blk_buf[s_blk_wr][s_blk_wr_off++] = (int16_t)s;

      // 当前块写满: 标记就绪并前进写指针
      if(s_blk_wr_off >= INMP441_BLOCK_SAMPLES)
      {
        s_blk_wr_off = 0;
        s_blk_state[s_blk_wr] = INMP441_BLK_READY;
        uint8_t next = (s_blk_wr + 1) % INMP441_BLOCK_NUM;

        // 下一块未被释放(缓冲满): 丢弃最旧块, 保证采集不中断
        if(next == s_blk_rd)
        {
          s_blk_rd = (s_blk_rd + 1) % INMP441_BLOCK_NUM;
          is_inmp_drop_cnt++;
        }
        s_blk_wr = next;
      }
    }
  }
}

// 初始化I2S主机RX + 启动采集任务(幂等)
esp_err_t H_INMP441_Init(void)
{
  if(s_i2s_rx) return ESP_OK;  // 已初始化, 幂等返回

  // 1. 复位乒乓块缓冲状态
  for(int i = 0; i < INMP441_BLOCK_NUM; i++) s_blk_state[i] = INMP441_BLK_FREE;
  s_blk_wr = 0;
  s_blk_rd = 0;
  s_blk_wr_off = 0;
  is_inmp_drop_cnt = 0;

  // 2. 创建I2S RX通道(主机模式)
  //    每desc最大511帧(stereo32bit=8B/帧), dma_frame_num=128帧≈1KB/desc
  //    原1024帧超出硬件限制被砍到511, 导致实际缓冲与预期不符
  i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
  chan_cfg.dma_desc_num = 8;      // 8个DMA descriptor -> 总~8KB
  chan_cfg.dma_frame_num = 128;   // 每desc 128帧≈1KB(硬件上限511帧内)
  esp_err_t ret = i2s_new_channel(&chan_cfg, NULL, &s_i2s_rx);
  if(ret != ESP_OK)
  {
    H_Debug("[INMP441] i2s_new_channel fail: %d\n", ret);
    return ret;
  }

  // 3. 配置标准Philips I2S: 32bit槽位/32bit采集
  //    stereo模式: INMP441是立体声协议, BCLK需=64xFS(左右声道各32个BCLK)
  //    用32bit采集避免24bit特殊处理导致的数据错位, 实测模块输出16bit
  //    有效数据左对齐在bit[31:16], 采集后右移16位提取(见采集任务)
  i2s_std_config_t std_cfg = {
    .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(INMP441_SAMPLE_RATE_HZ),
    .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_STEREO),
    .gpio_cfg = {
      .mclk = I2S_GPIO_UNUSED,
      .bclk = INMP441_BCLK_GPIO_DEF,
      .ws = INMP441_WS_GPIO_DEF,
      .din = INMP441_DIN_GPIO_DEF,
      .dout = I2S_GPIO_UNUSED,
      .invert_flags = {
        .mclk_inv = false,
        .bclk_inv = false,
        .ws_inv = false,
      },
    },
  };

  ret = i2s_channel_init_std_mode(s_i2s_rx, &std_cfg);
  if(ret != ESP_OK)
  {
    H_Debug("[INMP441] i2s_channel_init_std_mode fail: %d\n", ret);
    i2s_del_channel(s_i2s_rx);
    s_i2s_rx = NULL;
    return ret;
  }

  ret = i2s_channel_enable(s_i2s_rx);
  if(ret != ESP_OK)
  {
    H_Debug("[INMP441] i2s_channel_enable fail: %d\n", ret);
    i2s_del_channel(s_i2s_rx);
    s_i2s_rx = NULL;
    return ret;
  }

  // 4. 启动采集任务(优先级5, 4KB栈)
  BaseType_t ok = xTaskCreate(INMP441_Capture_Task, "inmp441_cap", 4096, NULL, 5, NULL);
  if(ok != pdPASS)
  {
    H_Debug("[INMP441] xTaskCreate fail\n");
    return ESP_FAIL;
  }

  // H_Debug("[INMP441] init ok: SR=%d, BCLK=%d, WS=%d, DIN=%d, L/R=GND\n",
  //         INMP441_SAMPLE_RATE_HZ, INMP441_BCLK_GPIO_DEF, INMP441_WS_GPIO_DEF, INMP441_DIN_GPIO_DEF);
  return ESP_OK;
}

// 获取一个就绪数据块(非阻塞, 零拷贝直接给指针)
// 返回块内样本数(4800, 即300ms), 0=暂无就绪块
// 注意: 拿到的指针读完必须调用 H_INMP441_ReleaseBlock() 释放,
//       不能长期持有(持有期间该块无法被采集复用)
int H_INMP441_GetBlock(const int16_t **block)
{
  if(block == NULL) return 0;
  if(s_blk_state[s_blk_rd] != INMP441_BLK_READY) return 0;

  *block = s_blk_buf[s_blk_rd];
  return INMP441_BLOCK_SAMPLES;
}

// 释放当前块(读完一块后调用, 让采集任务可复用该块)
void H_INMP441_ReleaseBlock(void)
{
  if(s_blk_state[s_blk_rd] == INMP441_BLK_READY)
  {
    s_blk_state[s_blk_rd] = INMP441_BLK_FREE;
    s_blk_rd = (s_blk_rd + 1) % INMP441_BLOCK_NUM;
  }
}

// 查询当前就绪块数(0~3)
int H_INMP441_ReadyCount(void)
{
  int cnt = 0;
  for(int i = 0; i < INMP441_BLOCK_NUM; i++)
  {
    if(s_blk_state[i] == INMP441_BLK_READY) cnt++;
  }
  return cnt;
}

// 清空所有就绪块(丢弃未消费数据)
// 用于ASR会话开始时丢弃残留旧音频, 建议在 is_inmp_open=0 时调用
void H_INMP441_Flush(void)
{
  for(int i = 0; i < INMP441_BLOCK_NUM; i++) s_blk_state[i] = INMP441_BLK_FREE;
  s_blk_rd = s_blk_wr;
  s_blk_wr_off = 0;
}


//是否开启ASR任务: 0=停止,1=运行ASR会话(采集+推流),2=准备结束,总结整段语句,
volatile uint8_t is_ASR_Run = 0;

//ASR会话是否进行中(内部状态)
static bool s_asr_session = false;

//通知屏幕切换至ASR识别界面
static bool BLE_ScrToAsr=false;

//ASR任务函数,主循环内10ms调用
//is_ASR_Run=1正常识别(静默); =2手动结束并总结; =0停止
void H_INMP_ASR_Task(void)
{
  // 手动结束+总结: 发末包让服务器返回修正后的完整文本
  if(is_ASR_Run == 2)
  {
    if(s_asr_session)
    {
      BLE_ScrToAsr=false;
      s_asr_session = false;
      is_inmp_open = 0;

      // 发送乒乓缓冲中剩余的就绪块
      const int16_t *blk;
      while(H_INMP441_GetBlock(&blk) > 0)
      {
        H_ASR_Send_Audio((const uint8_t *)blk, INMP441_BLOCK_SAMPLES * 2);
        H_INMP441_ReleaseBlock();
      }

      H_ASR_Stop();  // 发末包+打印[OffA]完整总结
    }
    is_ASR_Run = 0;  // 回空闲
    return;
  }

  // 空闲
  if(is_ASR_Run == 0)
  {
    // 防御: 会话被异常置0则收尾
    if(s_asr_session)
    {
      s_asr_session = false;
      is_inmp_open = 0;
      H_ASR_Stop();
    }
    return;
  }

  // is_ASR_Run == 1: 正常识别(静默推流)
  if(!s_asr_session)
  {
    if(BLE_ScrToAsr==false)
    {
      BLE_ScrToAsr=true;
      //通知stm32切换至识别界面
      H_BLE_Send_Str("[AsrSta]:\"1.1\"");
    }
    // 首次进入: 先建连, 连上后再开采集, 避免连接期乒乓缓冲堆积丢块(导致识别少字)
    s_asr_session = true;
    H_ASR_Start();       // 建连+发配置包(期间不采集)
    if(H_ASR_IsConnected())   // 连接成功才开采集推流
    {
      H_INMP441_Flush();  // 连上后清空残留旧数据
      is_inmp_open = 1;   // 开启采集推流
    }
    else
    {
      s_asr_session = false;  // 连接失败, 回空闲等待重新触发
      BLE_ScrToAsr=false;
      //通知stm32识别失败
      H_BLE_Send_Str("[AsrSta]:\"3.3\"");
    }
  }

  // 从乒乓缓冲取块推流给ASR
  const int16_t *blk;
  int samples = H_INMP441_GetBlock(&blk);
  if(samples > 0)
  {
    H_ASR_Send_Audio((const uint8_t *)blk, samples * 2);
    H_INMP441_ReleaseBlock();
  }
}
