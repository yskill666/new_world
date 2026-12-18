#include "dr16.h"

#include <string.h>

/* 18 字节原始协议位域（必须 packed，顺序严格对应 DR16 手册） */
typedef struct __attribute__((packed))
{
    uint16_t ch_rx : 11;
    uint16_t ch_ry : 11;
    uint16_t ch_lx : 11;
    uint16_t ch_ly : 11;
    uint8_t  sw_r  : 2;
    uint8_t  sw_l  : 2;
    int16_t  mouse_x;
    int16_t  mouse_y;
    int16_t  mouse_z;
    uint8_t  press_l;
    uint8_t  press_r;
    uint16_t key;
    uint16_t wheel;
} dr16_raw_t;

static dr16_data_t   s_dr16;
static bsp_uart_id_t s_uart_id = BSP_UART_COUNT;

static uint32_t dr16_lock(void)
{
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    return primask;
}

static void dr16_unlock(uint32_t primask)
{
    __set_PRIMASK(primask);
}

static bool ch_valid(uint16_t ch)
{
    if (ch < DR16_CH_MIN) return false;
    if (ch > DR16_CH_MAX) return false;
    return true;
}

static float ch_norm(uint16_t ch)
{
    return 2.0f * ((float)ch - (float)DR16_CH_MID) / (float)(DR16_CH_MAX - DR16_CH_MIN);
}

/* 串口收包回调：只处理长度正好 18 字节的完整帧 */
static void dr16_rx_cb(uint8_t *data, size_t len, void *ctx)
{
    (void)ctx;
    if (data == NULL) return;
    if (len != DR16_FRAME_SIZE) return;

    dr16_raw_t raw;
    memcpy(&raw, data, DR16_FRAME_SIZE);

    /* 范围校验：拦截干扰帧 */
    if (!ch_valid(raw.ch_rx)) return;
    if (!ch_valid(raw.ch_ry)) return;
    if (!ch_valid(raw.ch_lx)) return;
    if (!ch_valid(raw.ch_ly)) return;
    if (raw.sw_l == DR16_SW_ERR) return;
    if (raw.sw_r == DR16_SW_ERR) return;

    dr16_data_t parsed = {0};
    parsed.ch_rx        = ch_norm(raw.ch_rx);
    parsed.ch_ry        = ch_norm(raw.ch_ry);
    parsed.ch_lx        = ch_norm(raw.ch_lx);
    parsed.ch_ly        = ch_norm(raw.ch_ly);
    parsed.wheel        = ch_norm(raw.wheel);
    parsed.sw_l         = (dr16_sw_e)raw.sw_l;
    parsed.sw_r         = (dr16_sw_e)raw.sw_r;
    parsed.mouse_x      = raw.mouse_x;
    parsed.mouse_y      = raw.mouse_y;
    parsed.mouse_z      = raw.mouse_z;
    parsed.press_l      = raw.press_l;
    parsed.press_r      = raw.press_r;
    parsed.key          = raw.key;
    parsed.last_rx_tick = HAL_GetTick();
    parsed.valid        = true;
    parsed.online       = true;

    uint32_t primask = dr16_lock();
    s_dr16 = parsed;
    dr16_unlock(primask);
}

err_t dr16_init(bsp_uart_id_t uart_id)
{
    memset(&s_dr16, 0, sizeof(s_dr16));
    s_uart_id = uart_id;
    return bsp_uart_subscribe_rx_callback(uart_id, dr16_rx_cb, NULL);
}

void dr16_get_data(dr16_data_t *out)
{
    if (out == NULL) return;

    uint32_t now = HAL_GetTick();

    uint32_t primask = dr16_lock();
    dr16_data_t snap = s_dr16;
    dr16_unlock(primask);

    /* 未收到过帧或超时离线 -> 尝试拉起串口重连，并清零输出防飞车 */
    if (!snap.valid) {
        bsp_uart_try_recover_rx(s_uart_id);
        memset(out, 0, sizeof(*out));
        return;
    }
    if ((uint32_t)(now - snap.last_rx_tick) > DR16_OFFLINE_TIMEOUT_MS) {
        bsp_uart_try_recover_rx(s_uart_id);
        memset(out, 0, sizeof(*out));
        return;
    }

    snap.online = true;
    *out = snap;
}

bool dr16_is_online(uint32_t now_tick, uint32_t timeout_ms)
{
    uint32_t primask = dr16_lock();
    bool     valid     = s_dr16.valid;
    uint32_t last_tick = s_dr16.last_rx_tick;
    dr16_unlock(primask);

    if (!valid) return false;
    if ((uint32_t)(now_tick - last_tick) > timeout_ms) return false;
    return true;
}