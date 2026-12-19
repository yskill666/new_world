#include "chassis_dynamics.h"

#include <math.h>
#include <stddef.h>

/* ==================== 物理常量 ==================== */
#define CHASSIS_GRAVITY_N         (20.0f)   /* 车重等效项（用于 IMU 重力前馈） */
#define CHASSIS_WHEEL_RADIUS_M    (0.076f)  /* 轮子半径 (m) */
#define CHASSIS_TORQUE_TO_CURRENT (1000.0f) /* 力矩到电流换算系数 */
#define CHASSIS_SQRT2_OVER_2      (0.70710678118f)

#define CHASSIS_COM_RATIO_MAX     (0.8f)    /* 归一化偏移安全上限，防止单轮趋近 0 */
#define CHASSIS_TRIM_MIN          (0.05f)
#define CHASSIS_TRIM_MAX          (1.0f)

/* ==================== 内部状态 ==================== */
static float s_wheel_gain[CHASSIS_DYNAMICS_WHEEL_COUNT] = 
{
    1.0f, 1.0f, 1.0f, 1.0f
};

static float s_pitch = 0.0f;
static float s_roll  = 0.0f;
static float s_mp    = 0.0f;

static float clamp_range(float val, float min_val, float max_val)
{
    if (val < min_val)
    {
        return min_val;
    }
    if (val > max_val)
    {
        return max_val;
    }
    return val;
}

void chassis_dynamics_set_config(const chassis_dynamics_config_t *cfg)
{
    if (cfg == NULL)
    {
        return;
    }
    if (cfg->half_wheelbase_m <= 0.0f)
    {
        return;
    }
    if (cfg->half_track_m <= 0.0f)
    {
        return;
    }

    float gain = clamp_range(cfg->com_gain, 0.0f, CHASSIS_COM_GAIN_MAX);
    float dx   = clamp_range(gain * (cfg->dx_m / cfg->half_wheelbase_m),
                             -CHASSIS_COM_RATIO_MAX, CHASSIS_COM_RATIO_MAX);
    float dy   = clamp_range(gain * (cfg->dy_m / cfg->half_track_m),
                             -CHASSIS_COM_RATIO_MAX, CHASSIS_COM_RATIO_MAX);

    /* 解析归一化上限：(1 + |dx|) * (1 + |dy|)，保证权重严格在 (0, 1] */
    float inv_max = 1.0f / ((1.0f + fabsf(dx)) * (1.0f + fabsf(dy)));

    float l_weight[CHASSIS_DYNAMICS_WHEEL_COUNT];
    l_weight[0] = (1.0f + dx) * (1.0f + dy) * inv_max; /* FL: 4号 */
    l_weight[1] = (1.0f + dx) * (1.0f - dy) * inv_max; /* FR: 3号 */
    l_weight[2] = (1.0f - dx) * (1.0f + dy) * inv_max; /* RL: 2号 */
    l_weight[3] = (1.0f - dx) * (1.0f - dy) * inv_max; /* RR: 1号 */

    for (unsigned i = 0U; i < CHASSIS_DYNAMICS_WHEEL_COUNT; i++)
    {
        float trim = clamp_range(cfg->k_trim[i], CHASSIS_TRIM_MIN, CHASSIS_TRIM_MAX);
        s_wheel_gain[i] = l_weight[i] * trim;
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

    /* 坐标系：+X 前，+Y 左，+wz 顺时针；输出顺序 [FL, FR, RL, RR] */
    o[0] = (-s * vx - s * vy + wz) * s_wheel_gain[0]; /* FL: 4号 */
    o[1] = (-s * vx + s * vy + wz) * s_wheel_gain[1]; /* FR: 3号 */
    o[2] = ( s * vx + s * vy + wz) * s_wheel_gain[2]; /* RL: 2号 */
    o[3] = ( s * vx - s * vy + wz) * s_wheel_gain[3]; /* RR: 1号 */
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