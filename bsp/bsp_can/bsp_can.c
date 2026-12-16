#include "bsp_can.h"

#include <string.h>
#include "can.h"

/* ==================== 1. 临界区与内部私有变量 ==================== */

static uint32_t can_lock(void)
{
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    return primask;
}

static void can_unlock(uint32_t primask)
{
    __set_PRIMASK(primask);
}

/* 一张只有 2 格的对照表：0 号找 hcan1，1 号找 hcan2 */
static CAN_HandleTypeDef *const s_can_handles[BSP_CAN_COUNT] = {
    [BSP_CAN1] = &hcan1,
    [BSP_CAN2] = &hcan2,
};

/* 用来登记“谁订阅了接收通知” */
typedef struct {
    bsp_can_rx_cb_t cb; /* 回调函数指针（留的手机号） */
    void *ctx;          /* 附带上下文（备注信息） */
} can_sub_t;

static can_sub_t s_subs[BSP_CAN_COUNT][BSP_CAN_RX_SUB_MAX];
static uint8_t   s_sub_count[BSP_CAN_COUNT] = {0};

static bool           s_initialized = false;
static volatile err_t s_last_error  = OK;

/* ==================== 2. 滤波与启动辅助函数 ==================== */

/* 配置门卫（滤波器）：设为全通，所有 CAN 帧都放进 FIFO0 收件箱 */
static err_t config_can_filter(bsp_can_id_t id)
{
    CAN_HandleTypeDef *hcan = s_can_handles[id];
    CAN_FilterTypeDef filter = {0};

    /* STM32F4 规定 CAN1 用 0~13 号门卫，CAN2 用 14~27 号门卫，错开才不会冲突 */
    filter.FilterBank           = (id == BSP_CAN1) ? 0U : 14U;
    filter.SlaveStartFilterBank = 14U;
    filter.FilterMode           = CAN_FILTERMODE_IDMASK;  /* 掩码模式 */
    filter.FilterScale          = CAN_FILTERSCALE_32BIT;  /* 32 位宽 */
    filter.FilterIdHigh         = 0x0000U;
    filter.FilterIdLow          = 0x0000U;
    filter.FilterMaskIdHigh     = 0x0000U; /* 掩码全 0 = 谁都放行 */
    filter.FilterMaskIdLow      = 0x0000U;
    filter.FilterFIFOAssignment = CAN_RX_FIFO0; /* 放进 0 号收件箱 */
    filter.FilterActivation     = ENABLE;

    if (HAL_CAN_ConfigFilter(hcan, &filter) != HAL_OK)
    {
        return INIT_ERR;
    }
    return OK;
}

/* 启动单路 CAN：配门卫 -> 开机 -> 开收件中断 */
static err_t start_one_can(bsp_can_id_t id)
{
    CAN_HandleTypeDef *hcan = s_can_handles[id];

    if (config_can_filter(id) != OK)
    {
        return INIT_ERR;
    }
    if (HAL_CAN_Start(hcan) != HAL_OK)
    {
        return INIT_ERR;
    }
    if (HAL_CAN_ActivateNotification(hcan, CAN_IT_RX_FIFO0_MSG_PENDING) != HAL_OK)
    {
        return INIT_ERR;
    }
    return OK;
}

/* ==================== 3. 内部反查函数 ==================== */

/* 中断进来时只给了 hcan 指针，用这个函数反查出它是 BSP_CAN1 还是 BSP_CAN2 */
static bsp_can_id_t find_can_id(const CAN_HandleTypeDef *hcan)
{
    for (uint8_t i = 0; i < BSP_CAN_COUNT; i++)
    {
        if (s_can_handles[i] == hcan)
        {
            return (bsp_can_id_t)i;
        }
    }
    return BSP_CAN_COUNT;
}

/* ==================== 4. 公开函数 ==================== */

err_t bsp_can_init(void)
{
    if (s_initialized)
    {
        return OK;
    }

    for (uint8_t i = 0; i < BSP_CAN_COUNT; i++)
    {
        err_t err = start_one_can((bsp_can_id_t)i);
        if (err != OK)
        {
            s_last_error = err;
            return err;
        }
    }

    s_initialized = true;
    s_last_error = OK;
    return OK;
}

err_t bsp_can_subscribe(bsp_can_id_t id, bsp_can_rx_cb_t cb, void *ctx)
{
    if ((unsigned)id >= BSP_CAN_COUNT)
    {
        s_last_error = ARG_ERR;
        return ARG_ERR;
    }
    if (cb == NULL)
    {
        s_last_error = PTR_NULL;
        return PTR_NULL;
    }

    uint32_t primask = can_lock();

    /* 防重复注册：同一个回调 + 上下文已经注册过就直接返回 OK */
    for (uint8_t i = 0; i < s_sub_count[id]; i++)
    {
        if (s_subs[id][i].cb == cb && s_subs[id][i].ctx == ctx)
        {
            s_last_error = OK;
            can_unlock(primask);
            return OK;
        }
    }

    if (s_sub_count[id] >= BSP_CAN_RX_SUB_MAX)
    {
        s_last_error = FULL;
        can_unlock(primask);
        return FULL;
    }

    s_subs[id][s_sub_count[id]].cb  = cb;
    s_subs[id][s_sub_count[id]].ctx = ctx;
    s_sub_count[id]++;

    s_last_error = OK;
    can_unlock(primask);
    return OK;
}

err_t bsp_can_send(bsp_can_id_t can_id, const bsp_can_frame_t *frame)
{
    if ((unsigned)can_id >= BSP_CAN_COUNT)
    {
        s_last_error = ARG_ERR;
        return ARG_ERR;
    }
    if (frame == NULL)
    {
        s_last_error = PTR_NULL;
        return PTR_NULL;
    }
    if (frame->len > BSP_CAN_DATA_SIZE)
    {
        s_last_error = ARG_ERR;
        return ARG_ERR;
    }
    if (!s_initialized)
    {
        s_last_error = INIT_ERR;
        return INIT_ERR;
    }

    /* 组装发件头：填 ID 类型、帧 ID、数据长度 */
    CAN_TxHeaderTypeDef tx_hdr = {0};
    if (frame->is_ext)
    {
        tx_hdr.IDE   = CAN_ID_EXT;
        tx_hdr.ExtId = frame->id;
    }
    else
    {
        tx_hdr.IDE   = CAN_ID_STD;
        tx_hdr.StdId = frame->id;
    }
    tx_hdr.RTR                = CAN_RTR_DATA;
    tx_hdr.DLC                = frame->len;
    tx_hdr.TransmitGlobalTime = DISABLE;

    CAN_HandleTypeDef *hcan = s_can_handles[can_id];
    uint32_t tx_mailbox = 0;
    err_t ret = OK;

    /* 临界区保护：防止多任务同时抢占 CAN 硬件发送邮箱 */
    uint32_t primask = can_lock();
    if (HAL_CAN_GetTxMailboxesFreeLevel(hcan) == 0U)
    {
        ret = BUSY;
    }
    else if (HAL_CAN_AddTxMessage(hcan, &tx_hdr, (uint8_t *)frame->data, &tx_mailbox) != HAL_OK)
    {
        ret = BUSY;
    }
    s_last_error = ret;
    can_unlock(primask);

    return ret;
}

err_t bsp_can_get_last_error(void)
{
    return s_last_error;
}

/* ==================== 5. HAL 接收中断回调 ==================== */

/* 只要 FIFO0 掉进新帧，芯片就自动跳进这里 */
void HAL_CAN_RxFifo0MsgPendingCallback(CAN_HandleTypeDef *hcan)
{
    bsp_can_id_t can_id = find_can_id(hcan);
    if (can_id >= BSP_CAN_COUNT)
    {
        return;
    }

    /* 用 while 把收件箱里积压的帧全部取干净 */
    while (HAL_CAN_GetRxFifoFillLevel(hcan, CAN_RX_FIFO0) > 0U)
    {
        CAN_RxHeaderTypeDef rx_hdr = {0};
        bsp_can_frame_t frame = {0}; /* 每次清零，不足 8 字节尾部自动为 0 */

        if (HAL_CAN_GetRxMessage(hcan, CAN_RX_FIFO0, &rx_hdr, frame.data) != HAL_OK)
        {
            break;
        }

        frame.is_ext = (rx_hdr.IDE == CAN_ID_EXT);
        frame.id     = frame.is_ext ? rx_hdr.ExtId : rx_hdr.StdId;
        frame.len    = (rx_hdr.DLC <= BSP_CAN_DATA_SIZE) ? (uint8_t)rx_hdr.DLC : BSP_CAN_DATA_SIZE;

        /* 通知订阅者 */
        for (uint8_t i = 0; i < s_sub_count[can_id]; i++)
        {
            if (s_subs[can_id][i].cb != NULL)
            {
                s_subs[can_id][i].cb(can_id, &frame, s_subs[can_id][i].ctx);
            }
        }
    }
}