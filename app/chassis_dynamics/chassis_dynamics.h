#ifndef APP_CHASSIS_DYNAMICS_H
#define APP_CHASSIS_DYNAMICS_H

#define CHASSIS_DYNAMICS_WHEEL_COUNT (4U)

/** 单轮权重结构体：顺序固定 [FL, FR, RL, RR] = [4, 3, 2, 1] */
typedef struct {
    float l_weight[CHASSIS_DYNAMICS_WHEEL_COUNT]; /* 质心/力臂权重 (0.05..1.0) */
    float k_trim[CHASSIS_DYNAMICS_WHEEL_COUNT];   /* 单轮物理微调系数 (0.05..1.0) */
} chassis_dynamics_weight_t;

/* 可选：设置/读取权重参数（未调用时默认全 1.0f） */
void chassis_dynamics_set_weight(const chassis_dynamics_weight_t *weight);

void chassis_dynamics_set_com_offset(float front_ratio, float rear_ratio,
                                     float left_ratio, float right_ratio);

/* 与原工程完全一致的三个核心接口 */
void chassis_dynamics_set_attitude(float yaw, float pitch, float roll,
                                   float motor_yaw, float motor_pitch);

void chassis_dynamics_inverse(float vx, float vy, float wz,
                              float out[CHASSIS_DYNAMICS_WHEEL_COUNT]);

void chassis_dynamics_feedforward(
    float out_current[CHASSIS_DYNAMICS_WHEEL_COUNT]);

#endif /* APP_CHASSIS_DYNAMICS_H */