#include "RTT_task.h"
#include "cmsis_os.h"
#include "SEGGER_RTT.h"

void RTT_Task(void *argument)
{
    (void)argument;

    int count = 0;
    for(;;)
    {
        // 随心所欲地打印吧！
        SEGGER_RTT_printf(0, "Hello FreeRTOS! RTT任务正在跑，计数: %d\n", count++);
        osDelay(100); // 100ms
    }
}