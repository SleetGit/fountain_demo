/**
  * @file TB6612.h
  * @brief TB6612FNG 直流电机驱动（水泵，单方向）
  * @author SleetGit
  * @date 2026/11/25
  * @note  真值表：IN1=1 IN2=0 正转，IN1=0 IN2=0 滑行停止，IN1=1 IN2=1 短路刹车。
  *        外设（TIM3 + PA6/PB10/PB11/PB12）由 CubeMX 生成，本驱动只做 PWM 与电平控制。
  */
#ifndef TB6612_H
#define TB6612_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include "tim.h"        // htim3

// 方向脚：AIN1=PB11、AIN2=PB10
#define TB6612_AIN1_PORT         GPIOB
#define TB6612_AIN1_PIN          GPIO_PIN_11

#define TB6612_AIN2_PORT         GPIOB
#define TB6612_AIN2_PIN          GPIO_PIN_10

// 使能脚 PB12；模块把 STBY 直接接 3.3V 时改成 0
#define TB6612_USE_STBY          1
#define TB6612_STBY_PORT         GPIOB
#define TB6612_STBY_PIN          GPIO_PIN_12

// PWM：TIM3_CH1 = PA6，PSC=0 / ARR=3599 → 20 kHz
#define TB6612_PWM_TIMER         (&htim3)
#define TB6612_PWM_CHANNEL       TIM_CHANNEL_1
#define TB6612_PWM_PERIOD        3599u

// 占空比 100 对应 CCR = ARR+1
#define TB6612_PWM_MAX_VALUE     (TB6612_PWM_PERIOD + 1u)
#define TB6612_PWM_RESOLUTION    (TB6612_PWM_MAX_VALUE / 100u)      // 36

// 单方向：方向脚固定成这一组
#define TB6612_DIR_AIN1_SET      GPIO_PIN_SET
#define TB6612_DIR_AIN2_SET      GPIO_PIN_RESET

// 启动 PWM 并停机，重复调用安全
void TB6612_Init(void);

// 启动并设定转速：0 成功，-1 未初始化，-2 参数错
int TB6612_Start(int dutyRatio);

// 运行中调速，不改方向
int TB6612_SetDuty(int dutyRatio);

// 滑行停止（IN1=IN2=0，PWM=0）
int TB6612_Stop(void);

// 短路刹车（IN1=IN2=1），水泵用不到
int TB6612_Brake(void);

// STBY 使能：1 = 输出，0 = 待机
void TB6612_Enable(uint8_t on);

// 当前占空比 0~100；未初始化返回 -1
int TB6612_GetDuty(void);

#ifdef __cplusplus
}
#endif

#endif // TB6612_H
