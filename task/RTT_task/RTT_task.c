#include "RTT_task.h"
#include "cmsis_os.h"
#include "SEGGER_RTT.h"

/*
 * 函数名必须与 freertos.c 中的 __weak void RTT_task(void *) 同名，
 * 才能以强符号覆盖 CubeMX 生成的弱定义。
 */
void RTT_task(void *argument)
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
