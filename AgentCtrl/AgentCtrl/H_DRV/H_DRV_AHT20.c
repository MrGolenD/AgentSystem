#include "H_DRV_AHT20.h"



//总分钟数,用于aht20受VOC模块升温补偿
extern uint32_t AllMin;

#define AHT20_ADDR             (0x38 << 1)

#define AHT20_CMD_STATUS       0x71

#define AHT20_CMD_TRIGGER      0xAC
#define AHT20_CMD_PARAM1       0x33
#define AHT20_CMD_PARAM2       0x00

#define AHT20_MEASURE_WAIT_MS  80

typedef enum
{
    AHT20_STATE_IDLE = 0,
    AHT20_STATE_WAIT_MEASURE,
} AHT20_State_T;

extern I2C_HandleTypeDef hi2c1;

H_DRV_AHT20_Data_T AHT20_Data =
{
    .humidity = 0.0f,
    .temperature = 0.0f,
};

static AHT20_State_T aht20_state = AHT20_STATE_IDLE;
static uint32_t aht20_trigger_tick = 0;

/**********************************************************
 * @brief 读取状态寄存器
 * @return 状态字
 **********************************************************/
static uint8_t AHT20_ReadStatus(void)
{
    uint8_t status = 0xFF;
    H_BSP_I2C1M_SendByte(AHT20_ADDR,0x71);
    H_BSP_I2C1M_ReadBytes(AHT20_ADDR,&status,1);

    return status;
}

// 初始化AHT20
uint8_t H_DRV_AHT20_Init(void)
{
    uint8_t status;
    HAL_Delay(100);
    status = AHT20_ReadStatus();
    if(status==0x18)
    {
        // Debug("AHT20 Init OK\r\n");
        return 0;
    }
    else
    {
        // Debug("AHT20 Error\r\n");
        return 1;
    }
}

// 读取温湿度数据（非阻塞状态机）
void H_DRV_AHT20_Read(void)
{
    uint8_t txbuf[3];
    uint8_t rxbuf[7];
    uint32_t hum_raw;
    uint32_t temp_raw;
    float humidity;
    float temperature;

    switch (aht20_state)
    {
        case AHT20_STATE_IDLE:
            // 触发测量
            txbuf[0] = AHT20_CMD_TRIGGER;
            txbuf[1] = AHT20_CMD_PARAM1;
            txbuf[2] = AHT20_CMD_PARAM2;
            if (H_BSP_I2C1M_SendBytes(AHT20_ADDR, txbuf, 3) != HAL_OK)
            {
                return;
            }
            aht20_trigger_tick = HAL_GetTick();
            aht20_state = AHT20_STATE_WAIT_MEASURE;
            break;

        case AHT20_STATE_WAIT_MEASURE:
            // 上次触发后是否已过 80ms（1s 调用一次，必然满足）
            if ((HAL_GetTick() - aht20_trigger_tick) < AHT20_MEASURE_WAIT_MS)
            {
                return;
            }
            // 读取 7 字节
            memset(rxbuf, 0, sizeof(rxbuf));
            if (H_BSP_I2C1M_ReadBytes(AHT20_ADDR, rxbuf, 7) != HAL_OK)
            {
                aht20_state = AHT20_STATE_IDLE;
                return;
            }
            // Busy 位检查
            if (rxbuf[0] & 0x80)
            {
                aht20_state = AHT20_STATE_IDLE;
                return;
            }
            // 湿度 20bit
            hum_raw = ((uint32_t)rxbuf[1] << 12) | ((uint32_t)rxbuf[2] << 4) | ((uint32_t)(rxbuf[3] >> 4));
            // 温度 20bit
            temp_raw = ((uint32_t)(rxbuf[3] & 0x0F) << 16) | ((uint32_t)rxbuf[4] << 8) | ((uint32_t)rxbuf[5]);
            // 转换
            humidity = ((float)hum_raw * 100.0f) / 1048576.0f;
            temperature = ((float)temp_raw * 200.0f) / 1048576.0f - 50.0f;
            // 温度补偿VOC传感器发热
            if(AllMin<80){temperature=temperature-AllMin*0.225f;}
            // 范围检查
            if (humidity < 0.0f || humidity > 100.0f)
            {
                aht20_state = AHT20_STATE_IDLE;
                return;
            }
            if (temperature < -40.0f || temperature > 85.0f)
            {
                aht20_state = AHT20_STATE_IDLE;
                return;
            }
            // 更新有效数据
            AHT20_Data.temperature = temperature;
            AHT20_Data.humidity = humidity;
            aht20_state = AHT20_STATE_IDLE;

            // Debug("humi %.2f temp %.2f \n",AHT20_Data.humidity,AHT20_Data.temperature);
            // Debug("RAW:%02X %02X %02X %02X %02X %02X %02X\r\n",rxbuf[0],rxbuf[1],rxbuf[2],rxbuf[3],rxbuf[4],rxbuf[5],rxbuf[6]);

            // 立即触发下一次测量（流水线）
            txbuf[0] = AHT20_CMD_TRIGGER;
            txbuf[1] = AHT20_CMD_PARAM1;
            txbuf[2] = AHT20_CMD_PARAM2;
            if (H_BSP_I2C1M_SendBytes(AHT20_ADDR, txbuf, 3) != HAL_OK)
            {
                return;
            }
            aht20_trigger_tick = HAL_GetTick();
            aht20_state = AHT20_STATE_WAIT_MEASURE;
            break;
    }
}