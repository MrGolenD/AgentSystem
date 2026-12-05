#include "H_DRV_VOC.h"
#include "H_MID_Debug.h"
#include "i2c.h"

//(AGS10测量范围0~99999ppb)



//总分钟数,用于VOC长时间升温补偿
extern uint32_t AllMin;

extern I2C_HandleTypeDef hi2c2;

//VOC数据 初始给一个无效值
H_DRV_VOC_Data_t VOC_Data={0};

//AGS10从机地址(7bit地址0x1A,写指令0x34,读指令0x35)
#define VOC_ADDR            (0x1A<<1)
//数据采集寄存器
#define VOC_REG_DATA        0x00
//数据采集返回字节数(Data1~Data4+CRC)
#define VOC_RX_LEN          5
//采集间隔:手册采样周期≥2s,数据采集指令间隔不可小于1.5s(1s线程调用,此处限流)
#define VOC_READ_PERIOD_MS  2000
//上电预热时间(手册:预热时间≥120s)
#define VOC_PREHEAT_TIME    120
//采集VOC_AVG_NUM次数据,取平均值作为VOC参考值(更新周期2s*VOC_AVG_NUM≈6s)
#define VOC_AVG_NUM         3


//CRC8校验 初值0xFF 多项式0x31(x8+x5+x4+1)
static uint8_t VOC_CRC8(uint8_t *dat,uint8_t num)
{
    uint8_t i,byte,crc=0xFF;
    for(byte=0; byte<num; byte++)
    {
        crc^=(dat[byte]);
        for(i=0; i<8; i++)
        {
            if(crc & 0x80) crc=(crc<<1)^0x31;
            else crc=(crc<<1);
        }
    }
    return crc;
}


// //VOC初始化
// uint8_t H_DRV_VOC_Init(void)
// {

// }

//读取VOC数据
void H_DRV_VOC_Read(void)
{
    // Debug("VOC_Read\r\n");
    static uint8_t pre_heat=0;
    static uint32_t last_tick=0;
    static uint32_t voc_sum = 0;
    static uint8_t voc_count = 0;
    uint8_t txbuf[1];
    uint8_t rxbuf[VOC_RX_LEN];
    //预热120秒
    if(pre_heat < VOC_PREHEAT_TIME)
    {
        pre_heat++;
        return;
    }
    //限制采集间隔≥2s(1s线程调用)
    if((HAL_GetTick()-last_tick) < VOC_READ_PERIOD_MS)
    {
        return;
    }
    last_tick=HAL_GetTick();
    //写入数据采集寄存器(手册读命令:先写Register,再启动读时序)
    txbuf[0]=VOC_REG_DATA;
    if(HAL_I2C_Master_Transmit(&hi2c2,VOC_ADDR,txbuf,1,100)!=HAL_OK)
    {
        // Debug("VOC Write Error(00)\r\n");
        return;
    }
    //读取Data1~Data4+CRC
    if(HAL_I2C_Master_Receive(&hi2c2,VOC_ADDR,rxbuf,VOC_RX_LEN,100)!=HAL_OK)
    {
        // Debug("VOC Read Error(00)\r\n");
        return;
    }
    //CRC8校验
    if(VOC_CRC8(rxbuf,VOC_RX_LEN-1)!=rxbuf[VOC_RX_LEN-1])
    {
        // Debug("VOC CRC Error:%02X %02X %02X %02X %02X\r\n",rxbuf[0],rxbuf[1],rxbuf[2],rxbuf[3],rxbuf[4]);
        return;
    }
    //Status bit0:RDY=0数据已更新,RDY=1数据未更新或预热中
    if(rxbuf[0] & 0x01)
    {
        // Debug("VOC Not Ready(Status:%02X)\r\n",rxbuf[0]);
        return;
    }
    //TVOC数据(Data2~Data4,24bit,单位ppb)
    VOC_Data.val =((uint32_t)rxbuf[1]<<16)|((uint32_t)rxbuf[2]<<8)|rxbuf[3];
    //累计VOC_AVG_NUM次 减去时间升温补偿
    voc_sum += VOC_Data.val-AllMin;
    voc_count++;
    //未达到VOC_AVG_NUM次
    if(voc_count < VOC_AVG_NUM)
    {
        return;
    }
    //VOC_AVG_NUM次完成
    VOC_Data.ppb =(float)voc_sum / VOC_AVG_NUM;
    // Debug("VOC PPB=%.1f\r\n",VOC_Data.ppb);

    //清空，开始下一轮采集
    voc_sum = 0;
    voc_count = 0;

}
