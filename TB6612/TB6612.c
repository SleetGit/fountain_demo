/**
  * @file TB6612.c
  * @brief TB6612FNG 电机驱动（水泵，单方向）
  * @author SleetGit
  * @date 2026/11/25
  */

#include "TB6612.h"

static uint8_t s_inited = 0;   // 1 = PWM 已启动
static int     s_duty   = 0;   // 当前占空比 0~100

// 占空比转比较值，非法返回 -1
static int speed_convert(int dutyRatio)
{
    if ((dutyRatio < 0) || (dutyRatio > 100)) return -1;
    return (dutyRatio * (int) TB6612_PWM_RESOLUTION);
}

// 方向脚固定为"水泵正转"
static void dir_set_forward(void)
{
    HAL_GPIO_WritePin(TB6612_AIN1_PORT, TB6612_AIN1_PIN, TB6612_DIR_AIN1_SET);
    HAL_GPIO_WritePin(TB6612_AIN2_PORT, TB6612_AIN2_PIN, TB6612_DIR_AIN2_SET);
}

void TB6612_Init(void)
{
    // 引脚已由 MX_GPIO_Init 配好且初值低（STBY 低=待机）
    HAL_TIM_PWM_Start(TB6612_PWM_TIMER, TB6612_PWM_CHANNEL);
    __HAL_TIM_SET_COMPARE(TB6612_PWM_TIMER, TB6612_PWM_CHANNEL, 0);

    HAL_GPIO_WritePin(TB6612_AIN1_PORT, TB6612_AIN1_PIN, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(TB6612_AIN2_PORT, TB6612_AIN2_PIN, GPIO_PIN_RESET);

    TB6612_Enable(1);

    s_duty   = 0;
    s_inited = 1;
}

int TB6612_Start(int dutyRatio)
{
    int ccr;

    if (!s_inited) return -1;
    ccr = speed_convert(dutyRatio);
    if (ccr < 0) return -2;

    if (dutyRatio == 0) {
        return TB6612_Stop();          // 0% 等同停止
    }

    dir_set_forward();
    __HAL_TIM_SET_COMPARE(TB6612_PWM_TIMER, TB6612_PWM_CHANNEL, (uint32_t) ccr);
    s_duty = dutyRatio;

    return 0;
}

int TB6612_SetDuty(int dutyRatio)
{
    int ccr;

    if (!s_inited) return -1;
    ccr = speed_convert(dutyRatio);
    if (ccr < 0) return -2;

    if (dutyRatio == 0) {
        return TB6612_Stop();
    }

    // 停机后重新起步时补一次方向
    if (s_duty == 0) {
        dir_set_forward();
    }

    __HAL_TIM_SET_COMPARE(TB6612_PWM_TIMER, TB6612_PWM_CHANNEL, (uint32_t) ccr);
    s_duty = dutyRatio;

    return 0;
}

// 滑行停止：PWM 清零，IN1=IN2=0
int TB6612_Stop(void)
{
    if (!s_inited) return -1;

    __HAL_TIM_SET_COMPARE(TB6612_PWM_TIMER, TB6612_PWM_CHANNEL, 0);
    HAL_GPIO_WritePin(TB6612_AIN1_PORT, TB6612_AIN1_PIN, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(TB6612_AIN2_PORT, TB6612_AIN2_PIN, GPIO_PIN_RESET);
    s_duty = 0;

    return 0;
}

// 短路刹车：IN1=IN2=1
int TB6612_Brake(void)
{
    if (!s_inited) return -1;

    __HAL_TIM_SET_COMPARE(TB6612_PWM_TIMER, TB6612_PWM_CHANNEL, 0);
    HAL_GPIO_WritePin(TB6612_AIN1_PORT, TB6612_AIN1_PIN, GPIO_PIN_SET);
    HAL_GPIO_WritePin(TB6612_AIN2_PORT, TB6612_AIN2_PIN, GPIO_PIN_SET);
    s_duty = 0;

    return 0;
}

void TB6612_Enable(uint8_t on)
{
#if TB6612_USE_STBY
    HAL_GPIO_WritePin(TB6612_STBY_PORT, TB6612_STBY_PIN,
                      on ? GPIO_PIN_SET : GPIO_PIN_RESET);
#else
    (void) on;   // STBY 接 3.3V 时不可控
#endif
}

int TB6612_GetDuty(void)
{
    if (!s_inited) return -1;
    return s_duty;
}
