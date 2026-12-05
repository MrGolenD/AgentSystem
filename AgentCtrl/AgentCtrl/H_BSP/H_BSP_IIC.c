#include "H_BSP_IIC.h"

extern I2C_HandleTypeDef hi2c1;


/**
  * @brief  I2C1主机发送一个字节
  * @param  DevAddr 设备地址
  * @param  data    要发送的数据
  * @return 如果正常返回0,其他为异常值
  */
inline HAL_StatusTypeDef H_BSP_I2C1M_SendByte(uint16_t DevAddr,uint8_t data)
{
	return HAL_I2C_Master_Transmit(&hi2c1,DevAddr,&data,1,I2C1_POT_MS);
}

/**
  * @brief  I2C1主机发送多个字节
  * @param  DevAddr 设备地址
  * @param  pdata   数据指针
  * @return 如果正常返回0,其他为异常值
  */
inline HAL_StatusTypeDef H_BSP_I2C1M_SendBytes(uint16_t DevAddr,uint8_t* pdata,uint16_t length)
{
	return HAL_I2C_Master_Transmit(&hi2c1,DevAddr,pdata,length,I2C1_POT_MS);
}

/**
  * @brief  I2C1主读一个字节
  * @param  DevAddr 设备地址
  * @return 如果正常返回0,其他为异常值
  */
inline uint8_t H_BSP_I2C1M_ReadByte(uint16_t DevAddr)
{
  uint8_t ret = 0;
  HAL_I2C_Master_Receive(&hi2c1,DevAddr,&ret,1,I2C1_POT_MS);
  return ret;
}
/**
  * @brief  I2C1主机读多个字节
  * @param  DevAddr 设备地址
  * @param  pdata   数据指针
  * @param  length  数据长度
  * @return 如果正常返回0,其他为异常值
  */
inline HAL_StatusTypeDef H_BSP_I2C1M_ReadBytes(uint16_t DevAddr,uint8_t* pData,uint16_t length)
{
  return HAL_I2C_Master_Receive(&hi2c1,DevAddr,pData,length,I2C1_POT_MS);
}



/**
  * @brief  I2C1主机对从机内存操作发送一个字节
  *
  * @param  dev_addr  设备地址
  * @param  mem_addr  内存地址
  * @param  addr_size 设备内存地址的长度,参数:I2C_MEMADD_SIZE_8BIT/I2C_MEMADD_SIZE_16BIT
  * @param  data      数据
  *
  * @return 如果正常返回0,其他为异常值
  */
inline HAL_StatusTypeDef H_BSP_I2C1M_MemSendByte(uint16_t dev_addr,uint16_t mem_addr,uint16_t addr_size,uint8_t data)
{
  return HAL_I2C_Mem_Write(&hi2c1,dev_addr,mem_addr,addr_size,&data,1,I2C1_POT_MS);
}

/**
  * @brief  I2C1主机对从机内存操作发送多个字节
  * @param  dev_addr  设备地址
  * @param  mem_addr  内存地址
  * @param  addr_size 设备内存地址的长度,参数:I2C_MEMADD_SIZE_8BIT/I2C_MEMADD_SIZE_16BIT
  * @param  pData     数据指针
  * @param  length    长度
  * @return 如果正常返回0,其他为异常值
  */
inline HAL_StatusTypeDef H_BSP_I2C1M_MemSendBytes(uint16_t dev_addr,uint16_t mem_addr,uint16_t addr_size,uint8_t* pData,uint16_t length)
{
  return HAL_I2C_Mem_Write(&hi2c1,dev_addr,mem_addr,addr_size,pData,length,I2C1_POT_MS);
}

/**
  * @brief  I2C1主机对从机内存操作接收一个字节
  *
  * @param  dev_addr  设备地址
  * @param  mem_addr  内存地址
  * @param  addr_size 设备内存地址的长度,参数:I2C_MEMADD_SIZE_8BIT/I2C_MEMADD_SIZE_16BIT
  *
  * @return 返回的数据
  */
inline uint8_t H_BSP_I2C1M_MemReadByte(uint16_t dev_addr,uint16_t mem_addr,uint16_t addr_size)
{
  uint8_t ret = 0; 
  HAL_I2C_Mem_Read(&hi2c1,dev_addr,mem_addr,addr_size,&ret,1,I2C1_POT_MS);
  return ret;
}

/**
  * @brief  I2C1主机对从机内存操作接收多个字节
  *
  * @param  DevAddr 设备地址
  * @param  mem_addr  内存地址
  * @param  addr_size 设备内存地址的长度,参数:I2C_MEMADD_SIZE_8BIT/I2C_MEMADD_SIZE_16BIT
  * @param  pData   数据指针
  * @param  length  数据长度
  *
  * @return 如果正常返回0,其他为异常值
  */
inline HAL_StatusTypeDef H_BSP_I2C1M_MemReadBytes(uint16_t dev_addr,uint16_t mem_addr,uint16_t addr_size,uint8_t* pData,uint16_t length)
{
  return HAL_I2C_Mem_Read(&hi2c1,dev_addr,mem_addr,addr_size,pData,length,I2C1_POT_MS);
}
