#ifndef RTT_TASK_H
#define RTT_TASK_H

/*
 * 注意：函数名必须与 CubeMX 在 Core/Src/freertos.c 生成的 __weak void RTT_task(void *) 完全一致。
 * C 语言区分大小写，写成 RTT_Task 会变成另一个符号，链接后不会覆盖弱定义，
 * 且会被 -Wl,--gc-sections 当作未引用代码丢弃（连 SEGGER RTT 一起丢掉，结果 RTT 无任何输出）。
 */
void RTT_task(void *argument);

#endif
