#include "bsp_dwt.h"
#include "comp_cmd.h"
#include <stddef.h>


/*===============内部变量区==============*/
static uint32_t s_cpu_freq_hz = 0u;
static uint32_t s_cyccnt_last = 0u;
static uint32_t s_round_count = 0U;
static bsp_dwt_time_t s_sys_time = {0u, 0u, 0u}; // 系统时间结构体，单位为秒、毫秒、微秒

//===============内部函数区==============//
static uint64_t dwt_update_and_get_cycles(void)
{
    uint32_t primask = __get_PRIMASK(); /* 1. 保存关中断前的状态 */
    __disable_irq();                    /* 2. 关中断，防竞态 */

    uint32_t cnt_now = DWT->CYCCNT;
    if (cnt_now < s_cyccnt_last) 
    {
        s_round_count += 1u;            /* 3. 绕回一圈（2^32 个周期），圈数 +1 */
    }
    s_cyccnt_last = cnt_now;

    /* 4. 高 32 位放圈数，低 32 位放当前计数值，拼成 64 位总周期数 */
    uint64_t total_cycles = ((uint64_t)s_round_count << 32) | (uint64_t)cnt_now;

    __set_PRIMASK(primask);             /* 5. 恢复中断状态 */
    return total_cycles;
}

/*===============接口函数实现区==============*/
err_t bsp_dwt_init(uint32_t cpu_freq_mhz)
{
    if (cpu_freq_mhz == 0u) 
    {
        return ARG_ERR;
    }
    s_cyccnt_last = 0u;
    s_round_count = 0u;
    s_sys_time= (bsp_dwt_time_t){0u, 0u, 0u};
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk; // 1.打开cortex-m的调试跟踪功能

    DWT->CYCCNT = 0u; // 2.清零计数器
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk; // 3.使能周期计数器

    s_cpu_freq_hz = cpu_freq_mhz*1000000u; // 4.转换mhz为hz并且存起来（Hz）

    return OK;

}


float bsp_dwt_get_delta_t(uint32_t *cnt_last)
{
    //1.检查参数有效性
    if (cnt_last == NULL) 
    {
        return 0.0f;
    }
    if (s_cpu_freq_hz == 0u) 
    {
        return 0.0f;
    }
    //2.获取当前计数器值.
    uint32_t cnt_now = DWT->CYCCNT;
    //3.计算时间差值
    float dt=(float)(cnt_now - *cnt_last) / (float)s_cpu_freq_hz;

    //4.更新上次计数器值
    *cnt_last = cnt_now;

    return dt;

}

double bsp_dwt_get_delta_t64(uint32_t *cnt_last)
{
    //1.检查参数有效性
    if(cnt_last==NULL)
    {
        return 0.0f;
    }
    if(s_cpu_freq_hz==0u)
    {
        return 0.0f;
    }
    //2.获取当前计数器值.
    uint32_t cnt_now = DWT->CYCCNT;
    //3.计算时间差值
    double dt=(double)(cnt_now - *cnt_last) / (double)s_cpu_freq_hz;

    //4.更新上次计数器值
    *cnt_last = cnt_now;

    return dt;

}

err_t bsp_dwt_delay_s(float delay_s)
{
    if(s_cpu_freq_hz == 0u) 
    {
        return STATE_ERR;
    }
    if(delay_s < 0.0) 
    {
        return ARG_ERR;
    }
    if(delay_s == 0.0) 
    {
        return OK;
    }

    uint32_t tick_start = DWT->CYCCNT;
    uint32_t wait_cycles = (uint32_t)(delay_s * (float)s_cpu_freq_hz);

    while ((DWT->CYCCNT - tick_start) < wait_cycles) 
    {
        // 等待延时完成
    }

    return OK;
}

void bsp_dwt_sys_time_update(void)
{
    if (s_cpu_freq_hz == 0u) 
    {
    return;
    }
    uint64_t total_cycles = dwt_update_and_get_cycles();
    s_sys_time.s = (uint32_t)(total_cycles / s_cpu_freq_hz);
    uint64_t rem = total_cycles % s_cpu_freq_hz;
    s_sys_time.ms = (uint16_t)(rem / (s_cpu_freq_hz/ 1000u)); // 毫秒数
    rem           = rem % (s_cpu_freq_hz / 1000U);            /* 3. 算完毫秒后剩下的周期 */
    s_sys_time.us = (uint16_t)(rem / (s_cpu_freq_hz / 1000000U));// 微秒数
}

float bsp_dwt_get_timeline_s(void)
{
    bsp_dwt_sys_time_update();
    return (float)s_sys_time.s
         + (float)s_sys_time.ms * 0.001f
         + (float)s_sys_time.us * 0.000001f;
}

float bsp_dwt_get_timeline_ms(void)
{
    bsp_dwt_sys_time_update();
    return (float)s_sys_time.s * 1000.0f
         + (float)s_sys_time.ms
         + (float)s_sys_time.us * 0.001f;
}

uint64_t bsp_dwt_get_timeline_us(void)
{
    bsp_dwt_sys_time_update();
    return (uint64_t)s_sys_time.s * 1000000ULL
         + (uint64_t)s_sys_time.ms * 1000ULL
         + (uint64_t)s_sys_time.us;
}