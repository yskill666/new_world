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
#include "RTT_task.h"    /* 应用层任务原型，保证与下面的 __weak RTT_task 同名 */
#include "SEGGER_RTT.h"  /* 两个 fatal 钩子用它输出，不要换成 printf/UART（会阻塞或再炸一次） */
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
/* Definitions for defaultTask1 */
osThreadId_t defaultTask1Handle;
const osThreadAttr_t defaultTask1_attributes = {
  .name = "defaultTask1",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal1,
};
/* Definitions for RTT_task */
osThreadId_t RTT_taskHandle;
const osThreadAttr_t RTT_task_attributes = {
  .name = "RTT_task",
  .stack_size = 256 * 4,   /* 1KB：SEGGER_RTT_printf 调用链实测约 320B + Cortex-M4 上下文 */
  .priority = (osPriority_t) osPriorityLow,
};

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */

/* USER CODE END FunctionPrototypes */

void StartDefaultTask(void *argument);
void RTT_task(void *argument);

void MX_FREERTOS_Init(void); /* (MISRA C 2004 rule 8.1) */

/* Hook prototypes */
void configureTimerForRunTimeStats(void);
unsigned long getRunTimeCounterValue(void);
void vApplicationStackOverflowHook(xTaskHandle xTask, signed char *pcTaskName);
void vApplicationMallocFailedHook(void);

/* USER CODE BEGIN 1 */
/* Functions needed when configGENERATE_RUN_TIME_STATS is on */
__weak void configureTimerForRunTimeStats(void)
{

}

__weak unsigned long getRunTimeCounterValue(void)
{
return 0;
}
/* USER CODE END 1 */

/* USER CODE BEGIN 4 */
/**
  * @brief  任务栈溢出钩子：configCHECK_FOR_STACK_OVERFLOW = 2 时由内核在
  *         PendSV 里调用（Handler 模式，用的是 MSP 主栈，不是溢出任务那条栈）。
  *         这里只能用非阻塞输出：不许 osDelay / printf / 动态分配。
  *         SEGGER_RTT_printf 的格式化缓冲区是静态的（64B），默认 NO_BLOCK_SKIP
  *         模式不会等锁，所以是最安全的“遗言”输出方式。
  */
void vApplicationStackOverflowHook(xTaskHandle xTask, signed char *pcTaskName)
{
   (void)xTask;
   SEGGER_RTT_printf(0, "\r\n[FATAL] 任务栈溢出！任务名: %s\r\n", (const char *)pcTaskName);
   taskDISABLE_INTERRUPTS();
   for(;;)
   {
      /* 卡死在这里是故意的：接上调试器就能看 pcTaskName、各任务栈内容。
         要修复就回 .ioc 把该任务的 Stack Size 调大，或减少函数内大数组。 */
   }
}
/* USER CODE END 4 */

/* USER CODE BEGIN 5 */
/**
  * @brief  堆分配失败钩子：configUSE_MALLOC_FAILED_HOOK = 1 时由 pvPortMalloc 调用。
  *         常见原因：configTOTAL_HEAP_SIZE 太小，或任务/队列创建得太多。
  */
void vApplicationMallocFailedHook(void)
{
   SEGGER_RTT_printf(0, "\r\n[FATAL] 堆分配失败！当前空闲堆: %u 字节\r\n",
                     (unsigned int)xPortGetFreeHeapSize());
   taskDISABLE_INTERRUPTS();
   for(;;)
   {
      /* 同上：处理办法是把 FreeRTOSConfig.h 的 configTOTAL_HEAP_SIZE 调大。 */
   }
}
/* USER CODE END 5 */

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

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of defaultTask1 */
  defaultTask1Handle = osThreadNew(StartDefaultTask, NULL, &defaultTask1_attributes);

  /* creation of RTT_task */
  RTT_taskHandle = osThreadNew(RTT_task, NULL, &RTT_task_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
  /* add threads, ... */
  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  /* add events, ... */
  /* USER CODE END RTOS_EVENTS */

}

/* USER CODE BEGIN Header_StartDefaultTask */
/**
  * @brief  Function implementing the defaultTask1 thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_StartDefaultTask */
__weak void StartDefaultTask(void *argument)
{
  /* USER CODE BEGIN StartDefaultTask */
  /* Infinite loop */
  for(;;)
  {
    osDelay(1);
  }
  /* USER CODE END StartDefaultTask */
}

/* USER CODE BEGIN Header_RTT_task */
/**
* @brief Function implementing the RTT_task thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_RTT_task */
__weak void RTT_task(void *argument)
{
  /* USER CODE BEGIN Header_RTT_task */
  /* Infinite loop */
  for(;;)
  {
    osDelay(1);
  }
  /* USER CODE END Header_RTT_task */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

/* USER CODE END Application */

