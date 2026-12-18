#include "chassis_dynamics.h"

#include <math.h>
#include <stddef.h>

/* ==================== 物理参数 ==================== */
#define CHASSIS_GRAVITY_N         (20.0f)   /* 车重等效项（用于 IMU 重力前馈） */
#define CHASSIS_WHEEL_RADIUS_M    (0.076f)  /* 轮子半径 (m) */
#define CHASSIS_TORQUE_TO_CURRENT (1000.0f) /* 力矩到电流换算系数 */
#define CHASSIS_SQRT2_OVER_2      (0.70710678118f)

/* ==================== 内部状态 ==================== */
static chassis_dynamics_weight_t s_weight = {
    .l_weight = {1.0f, 1.0f, 1.0f, 1.0f},
    .k_trim   = {1.0f, 1.0f, 1.0f, 1.0f},
};

static float s_pitch = 0.0f;
static float s_roll  = 0.0f;
static float s_mp    = 0.0f;

static float clamp_weight(float w)
{
    if (w < 0.05f)
    {
        return 0.05f;
    }
    if (w > 1.0f)
    {
        return 1.0f;
    }
    return w;
}

void chassis_dynamics_set_weight(const chassis_dynamics_weight_t *weight)
{
    if (weight == NULL)
    {
        return;
    }

    for (unsigned i = 0U; i < CHASSIS_DYNAMICS_WHEEL_COUNT; i++)
    {
        s_weight.l_weight[i] = clamp_weight(weight->l_weight[i]);
        s_weight.k_trim[i]   = clamp_weight(weight->k_trim[i]);
    }
}

void chassis_dynamics_set_com_offset(float front_ratio, float rear_ratio,
                                     float left_ratio, float right_ratio)
{
    if (front_ratio <= 0.0f)
    {
        return;
    }
    if (rear_ratio <= 0.0f)
    {
        return;
    }
    if (left_ratio <= 0.0f)
    {
        return;
    }
    if (right_ratio <= 0.0f)
    {
        return;
    }

    /* 力矩平衡：离质心近的一侧出更大的力，权重与距离占比互换 */
    float raw[CHASSIS_DYNAMICS_WHEEL_COUNT];
    raw[0] = rear_ratio  * right_ratio; /* FL */
    raw[1] = rear_ratio  * left_ratio;  /* FR */
    raw[2] = front_ratio * right_ratio; /* RL */
    raw[3] = front_ratio * left_ratio;  /* RR */

    float max_raw = 0.0f;
    for (unsigned i = 0U; i < CHASSIS_DYNAMICS_WHEEL_COUNT; i++)
    {
        if (raw[i] > max_raw)
        {
            max_raw = raw[i];
        }
    }

    if (max_raw <= 0.0f)
    {
        return;
    }

    for (unsigned i = 0U; i < CHASSIS_DYNAMICS_WHEEL_COUNT; i++)
    {
        s_weight.l_weight[i] = clamp_weight(raw[i] / max_raw);
    }
}

void chassis_dynamics_set_attitude(float y, float p, float r,
                                   float my, float mp)
{
    (void)y;
    (void)my;
    s_pitch = p;
    s_roll  = r;
    s_mp    = mp;
}

void chassis_dynamics_inverse(float vx, float vy, float wz,
                              float o[CHASSIS_DYNAMICS_WHEEL_COUNT])
{
    if (o == NULL)
    {
        return;
    }

    const float s = CHASSIS_SQRT2_OVER_2;

    float base[CHASSIS_DYNAMICS_WHEEL_COUNT];
    base[0] = -s * vx - s * vy + wz; /* FL: 4号 */
    base[1] = -s * vx + s * vy + wz; /* FR: 3号 */
    base[2] =  s * vx + s * vy + wz; /* RL: 2号 */
    base[3] =  s * vx - s * vy + wz; /* RR: 1号 */

    for (unsigned i = 0U; i < CHASSIS_DYNAMICS_WHEEL_COUNT; i++)
    {
        float gain = s_weight.l_weight[i] * s_weight.k_trim[i];
        o[i] = base[i] * gain;
    }
}

void chassis_dynamics_feedforward(float o[CHASSIS_DYNAMICS_WHEEL_COUNT])
{
    if (o == NULL)
    {
        return;
    }

    float p = s_pitch - s_mp;
    float r = s_roll;
    float q = 1.41421356237f * CHASSIS_WHEEL_RADIUS_M * CHASSIS_TORQUE_TO_CURRENT;

    /* 未接 IMU 时 s_pitch / s_roll / s_mp 均为 0，输出自然为 0 */
    o[0] = (-CHASSIS_GRAVITY_N * sinf(r) - CHASSIS_GRAVITY_N * sinf(p)) * q;
    o[1] = ( CHASSIS_GRAVITY_N * sinf(r) - CHASSIS_GRAVITY_N * sinf(p)) * q;
    o[2] = (-CHASSIS_GRAVITY_N * sinf(r) + CHASSIS_GRAVITY_N * sinf(p)) * q;
    o[3] = ( CHASSIS_GRAVITY_N * sinf(r) + CHASSIS_GRAVITY_N * sinf(p)) * q;
}