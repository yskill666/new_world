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

/* 对照表：0 号找 hcan1，1 号找 hcan2 */
static CAN_HandleTypeDef *const s_can_handles[BSP_CAN_COUNT] = {
    [BSP_CAN1] = &hcan1,
    [BSP_CAN2] = &hcan2,
};

/* 接收 FIFO 分配：CAN1 用 FIFO1，CAN2 用 FIFO0，错开避免抢同一个箱子 */
static const uint32_t s_can_rx_fifo[BSP_CAN_COUNT] = {
    [BSP_CAN1] = CAN_RX_FIFO1,
    [BSP_CAN2] = CAN_RX_FIFO0,
};

/* 订阅登记表 */
typedef struct {
    bsp_can_rx_cb_t cb;
    void *ctx;
} can_sub_t;

static can_sub_t s_subs[BSP_CAN_COUNT][BSP_CAN_RX_SUB_MAX];
static uint8_t   s_sub_count[BSP_CAN_COUNT] = {0};

static bool           s_initialized = false;
static bool           s_started     = false;
static volatile err_t s_last_error  = OK;

/* ==================== 2. 滤波与启动辅助函数 ==================== */

/* 配置滤波器：设为全通，CAN1 进 FIFO1，CAN2 进 FIFO0 */
static err_t config_can_filter(bsp_can_id_t id)
{
    CAN_HandleTypeDef *hcan = s_can_handles[id];
    CAN_FilterTypeDef filter = {0};

    /* STM32F4 规定 CAN1 用 0~13 号，CAN2 用 14~27 号 */
    filter.FilterBank           = (id == BSP_CAN1) ? 0U : 14U;
    filter.SlaveStartFilterBank = 14U;
    filter.FilterMode           = CAN_FILTERMODE_IDMASK;
    filter.FilterScale          = CAN_FILTERSCALE_32BIT;
    filter.FilterIdHigh         = 0x0000U;
    filter.FilterIdLow          = 0x0000U;
    filter.FilterMaskIdHigh     = 0x0000U;
    filter.FilterMaskIdLow      = 0x0000U;
    filter.FilterFIFOAssignment = s_can_rx_fifo[id];
    filter.FilterActivation     = ENABLE;

    if (HAL_CAN_ConfigFilter(hcan, &filter) != HAL_OK)
    {
        return INIT_ERR;
    }
    return OK;
}

/* 启动单路 CAN：开机 -> 开对应 FIFO 的收件中断 */
static err_t start_one_can(bsp_can_id_t id)
{
    CAN_HandleTypeDef *hcan = s_can_handles[id];
    uint32_t rx_it = (s_can_rx_fifo[id] == CAN_RX_FIFO1)
                         ? CAN_IT_RX_FIFO1_MSG_PENDING
                         : CAN_IT_RX_FIFO0_MSG_PENDING;

    if (HAL_CAN_Start(hcan) != HAL_OK)
    {
        return INIT_ERR;
    }
    if (HAL_CAN_ActivateNotification(hcan, rx_it) != HAL_OK)
    {
        return INIT_ERR;
    }
    return OK;
}

/* ==================== 3. 内部反查函数 ==================== */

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

/* 只配滤波器与清空状态，不启动总线 */
err_t bsp_can_init(void)
{
    if (s_initialized)
    {
        return OK;
    }

    memset(s_subs, 0, sizeof(s_subs));
    memset(s_sub_count, 0, sizeof(s_sub_count));

    for (uint8_t i = 0; i < BSP_CAN_COUNT; i++)
    {
        err_t err = config_can_filter((bsp_can_id_t)i);
        if (err != OK)
        {
            s_last_error = err;
            return err;
        }
    }

    s_started     = false;
    s_initialized = true;
    s_last_error  = OK;
    return OK;
}

/* 所有设备完成 subscribe 后统一启动，并锁定订阅表 */
err_t bsp_can_start(void)
{
    if (!s_initialized)
    {
        s_last_error = INIT_ERR;
        return INIT_ERR;
    }
    if (s_started)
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

    s_started    = true;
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

    /* 防重复注册 */
    for (uint8_t i = 0; i < s_sub_count[id]; i++)
    {
        if (s_subs[id][i].cb == cb)
        {
            if (s_subs[id][i].ctx == ctx)
            {
                s_last_error = OK;
                can_unlock(primask);
                return OK;
            }
        }
    }

    /* 总线启动后禁止再新增订阅者 */
    if (s_started)
    {
        s_last_error = STATE_ERR;
        can_unlock(primask);
        return STATE_ERR;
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
    if (!s_started)
    {
        s_last_error = INIT_ERR;
        return INIT_ERR;
    }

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

    uint32_t primask = can_lock();
    if (HAL_CAN_GetTxMailboxesFreeLevel(hcan) == 0U)
    {
        ret = BUSY;
    }
    else
    {
        if (HAL_CAN_AddTxMessage(hcan, &tx_hdr, (uint8_t *)frame->data, &tx_mailbox) != HAL_OK)
        {
            ret = BUSY;
        }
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

static void handle_can_rx_fifo(CAN_HandleTypeDef *hcan, uint32_t fifo)
{
    bsp_can_id_t can_id = find_can_id(hcan);
    if (can_id >= BSP_CAN_COUNT)
    {
        return;
    }

    while (HAL_CAN_GetRxFifoFillLevel(hcan, fifo) > 0U)
    {
        CAN_RxHeaderTypeDef rx_hdr = {0};
        bsp_can_frame_t frame = {0};

        if (HAL_CAN_GetRxMessage(hcan, fifo, &rx_hdr, frame.data) != HAL_OK)
        {
            break;
        }

        frame.is_ext = (rx_hdr.IDE == CAN_ID_EXT);
        frame.id     = frame.is_ext ? rx_hdr.ExtId : rx_hdr.StdId;
        frame.len    = (rx_hdr.DLC <= BSP_CAN_DATA_SIZE) ? (uint8_t)rx_hdr.DLC : BSP_CAN_DATA_SIZE;

        for (uint8_t i = 0; i < s_sub_count[can_id]; i++)
        {
            if (s_subs[can_id][i].cb != NULL)
            {
                s_subs[can_id][i].cb(can_id, &frame, s_subs[can_id][i].ctx);
            }
        }
    }
}

void HAL_CAN_RxFifo0MsgPendingCallback(CAN_HandleTypeDef *hcan)
{
    handle_can_rx_fifo(hcan, CAN_RX_FIFO0);
}

void HAL_CAN_RxFifo1MsgPendingCallback(CAN_HandleTypeDef *hcan)
{
    handle_can_rx_fifo(hcan, CAN_RX_FIFO1);
}