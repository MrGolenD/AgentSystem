/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * File Name          : freertos.c
  * Description        : Code for freertos applications
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "FreeRTOS.h"
#include "task.h"
#include "main.h"
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN Variables */

/* USER CODE END Variables */
/* Definitions for Debug_Task */
osThreadId_t Debug_TaskHandle;
const osThreadAttr_t Debug_Task_attributes = {
  .name = "Debug_Task",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityLow1,
};
/* Definitions for BLE_Task */
osThreadId_t BLE_TaskHandle;
const osThreadAttr_t BLE_Task_attributes = {
  .name = "BLE_Task",
  .stack_size = 512 * 4,
  .priority = (osPriority_t) osPriorityBelowNormal1,
};
/* Definitions for HMI_Data_Queue */
osMessageQueueId_t HMI_Data_QueueHandle;
const osMessageQueueAttr_t HMI_Data_Queue_attributes = {
  .name = "HMI_Data_Queue"
};
/* Definitions for Uart3Rcv */
osSemaphoreId_t Uart3RcvHandle;
const osSemaphoreAttr_t Uart3Rcv_attributes = {
  .name = "Uart3Rcv"
};
/* Definitions for HMI_Rcv */
osSemaphoreId_t HMI_RcvHandle;
const osSemaphoreAttr_t HMI_Rcv_attributes = {
  .name = "HMI_Rcv"
};
/* Definitions for HMI_Send */
osSemaphoreId_t HMI_SendHandle;
const osSemaphoreAttr_t HMI_Send_attributes = {
  .name = "HMI_Send"
};

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */

/* USER CODE END FunctionPrototypes */

void Start_Debug_Task(void *argument);
void Start_BLE_Task(void *argument);

void MX_FREERTOS_Init(void); /* (MISRA C 2004 rule 8.1) */

/**
  * @brief  FreeRTOS initialization
  * @param  None
  * @retval None
  */
void MX_FREERTOS_Init(void) {
  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */
  /* USER CODE END RTOS_MUTEX */

  /* Create the semaphores(s) */
  /* creation of Uart3Rcv */
  Uart3RcvHandle = osSemaphoreNew(1, 0, &Uart3Rcv_attributes);

  /* creation of HMI_Rcv */
  HMI_RcvHandle = osSemaphoreNew(1, 0, &HMI_Rcv_attributes);

  /* creation of HMI_Send */
  HMI_SendHandle = osSemaphoreNew(1, 0, &HMI_Send_attributes);

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* Create the queue(s) */
  /* creation of HMI_Data_Queue */
  HMI_Data_QueueHandle = osMessageQueueNew (10, 12, &HMI_Data_Queue_attributes);

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of Debug_Task */
  Debug_TaskHandle = osThreadNew(Start_Debug_Task, NULL, &Debug_Task_attributes);

  /* creation of BLE_Task */
  BLE_TaskHandle = osThreadNew(Start_BLE_Task, NULL, &BLE_Task_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
  /* add threads, ... */
  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  /* add events, ... */
  /* USER CODE END RTOS_EVENTS */

}

/* USER CODE BEGIN Header_Start_Debug_Task */
/**
  * @brief  Function implementing the Debug_Task thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_Start_Debug_Task */
__weak void Start_Debug_Task(void *argument)
{
  /* USER CODE BEGIN Start_Debug_Task */
  /* Infinite loop */
  for(;;)
  {
    osDelay(1);
  }
  /* USER CODE END Start_Debug_Task */
}

/* USER CODE BEGIN Header_Start_BLE_Task */
/**
* @brief Function implementing the BLE_Task thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_Start_BLE_Task */
__weak void Start_BLE_Task(void *argument)
{
  /* USER CODE BEGIN Start_BLE_Task */
  /* Infinite loop */
  for(;;)
  {
    osDelay(1);
  }
  /* USER CODE END Start_BLE_Task */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

/* USER CODE END Application */

