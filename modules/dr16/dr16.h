#ifndef DR16_H
#define DR16_H

#include <stdbool.h>
#include <stdint.h>
#include "bsp_uart.h"
#include "comp_cmd.h"

#define DR16_FRAME_SIZE         (18U)
#define DR16_OFFLINE_TIMEOUT_MS (20U) /* 超过 20ms 没新帧视为离线 */

#define DR16_CH_MIN             (364U)
#define DR16_CH_MID             (1024U)
#define DR16_CH_MAX             (1684U)

/* 拨杆位置（对应大疆协议 1/3/2） */
typedef enum {
    DR16_SW_ERR  = 0,
    DR16_SW_UP   = 1,
    DR16_SW_DOWN = 2,
    DR16_SW_MID  = 3,
} dr16_sw_e;

/* 解算后的遥控器数据快照（摇杆已归一化到 -1.0 ~ +1.0） */
typedef struct {
    float ch_rx; /* 右摇杆左右 */
    float ch_ry; /* 右摇杆前后 */
    float ch_lx; /* 左摇杆左右 */
    float ch_ly; /* 左摇杆前后 */
    float wheel; /* 拨轮 */

    dr16_sw_e sw_l; /* 左拨杆 */
    dr16_sw_e sw_r; /* 右拨杆 */

    int16_t mouse_x;
    int16_t mouse_y;
    int16_t mouse_z;
    uint8_t press_l;
    uint8_t press_r;
    uint16_t key;

    uint32_t last_rx_tick; /* 最近一次收到合法帧的 HAL_GetTick() */
    bool valid;     /* 是否至少收过一帧合法数据 */
    bool online;           
} dr16_data_t;

/* 初始化并绑定到指定串口（如 BSP_UART2） */
err_t dr16_init(bsp_uart_id_t uart_id);

/* 读取最新遥控器快照（内部加锁拷贝，多任务安全） */
void dr16_get_data(dr16_data_t *out);

/* 判断遥控器是否在线 */
bool dr16_is_online(uint32_t now_tick, uint32_t timeout_ms);

#endif /* DR16_H */