#include "H_BSP_UART.h"



//屏幕
extern UART_HandleTypeDef huart1; 
//蓝牙
extern UART_HandleTypeDef huart2;
//语音
extern UART_HandleTypeDef huart3;
//调试
extern UART_HandleTypeDef huart6;


// 串口1缓存
uint8_t uart1RxBuffer[256];
// 串口1数据长度
uint16_t uart1_len;
// 串口2缓存
uint8_t uart2RxBuffer[256];
// 串口2数据长度
uint16_t uart2_len;

extern osSemaphoreId_t Uart3RcvHandle;
extern osSemaphoreId_t HMI_RcvHandle;
extern osSemaphoreId_t HMI_SendHandle;


//串口初始化程序
void H_BSP_UART_INIT()
{
	HAL_UARTEx_ReceiveToIdle_DMA(&huart1,uart1RxBuffer,sizeof(uart1RxBuffer) - 1);
	HAL_UARTEx_ReceiveToIdle_DMA(&huart2,uart2RxBuffer,sizeof(uart2RxBuffer) - 1);
	//有问题,打开之后所有串口无法接收???
	//HAL_UARTEx_ReceiveToIdle(&huart4,uart4RxBuffer,sizeof(uart4RxBuffer) - 1,&uart4_len,10);
		
}

//屏幕串口1阻塞发送 阻塞注意超时检测,过短会造成数据截断
void H_BSP_UART1_Block_Transmit(const uint8_t *pData, uint16_t Size)
{
	HAL_UART_Transmit(&huart1,pData,Size,100);
}

//屏幕串口1DMA发送数据
void H_BSP_UART1_DMA_Transmit(const uint8_t *pData, uint16_t Size)
{
	HAL_UART_Transmit_DMA(&huart1,pData,Size);
}

//蓝牙串口2阻塞发送数据 阻塞注意超时检测,过短会造成数据截断
void H_BSP_UART2_Block_Transmit(const uint8_t *pData, uint16_t Size)
{
	HAL_UART_Transmit(&huart2,pData,Size,100);
}

//蓝牙串口2DMA发送数据
void H_BSP_UART2_DMA_Transmit(const uint8_t *pData, uint16_t Size)
{
	HAL_UART_Transmit_DMA(&huart2,pData,Size);
}

//语音串口3阻塞发送数据 阻塞注意超时检测,过短会造成数据截断
void H_BSP_UART3_Block_Transmit(const uint8_t *pData, uint16_t Size)
{
	HAL_UART_Transmit(&huart3,pData,Size,100);
}

//语音串口3DMA发送数据
void H_BSP_UART3_DMA_Transmit(const uint8_t *pData, uint16_t Size)
{
	HAL_UART_Transmit_DMA(&huart3,pData,Size);
}

//调试串口6阻塞发送数据 阻塞注意超时检测,过短会造成数据截断
void H_BSP_UART6_Block_Transmit(const uint8_t *pData, uint16_t Size)
{
	HAL_UART_Transmit(&huart6,pData,Size,100);
}

//调试串口6DMA发送数据
void H_BSP_UART6_DMA_Transmit(const uint8_t *pData, uint16_t Size)
{
	HAL_UART_Transmit_DMA(&huart6,pData,Size);
}

	


//串口发送完成则进入回调函数
void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart)
{
	//屏幕串口
	if(huart == &huart1)
	{
		xSemaphoreGiveFromISR(HMI_SendHandle,NULL);
	}

}

//串口事件回调函数
void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size)
{
	//蓝牙串口完成接收
	if(huart == &huart2)
	{
    //  串口数据处理的地方          
		//if(Size<127){uart3RxBuffer[Size] = '\n';}
    //H_BSP_UART1_Block_Transmit(uart3RxBuffer,Size+1);
		uart2_len=Size;
		//释放信号量,数据准备就绪(中断专用ISR)
		xSemaphoreGiveFromISR(Uart3RcvHandle,NULL);
	}
	
	//屏幕串口完成接收
	if(huart == &huart1)
	{
		//释放信号量,数据准备就绪(中断专用ISR)
		xSemaphoreGiveFromISR(HMI_RcvHandle,NULL);
	}
}

//串口错误中断处理函数
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
	if (huart->ErrorCode & HAL_UART_ERROR_ORE) 
	{
		// 处理溢出错误
	}
	if (huart->ErrorCode & HAL_UART_ERROR_FE) 
	{
		// 处理帧错误
	}
	if (huart->ErrorCode & HAL_UART_ERROR_NE) 
	{
		// 处理噪声
	}
	if (huart->ErrorCode & HAL_UART_ERROR_PE) 
	{
		// 处理校验错误
	}
}
