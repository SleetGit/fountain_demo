#include "WS2812.h"
#include "tim.h"

// 全局数组，放在静态区，DMA 搬数据时绝对安全
// 布局：[0..79] 帧头复位(0) | [80..799] 30 灯数据 | [800..879] 帧尾复位(0)
uint16_t RGB_buffur[WS2812_BUF_LEN] = { 0 };

// 1 = 上一帧还在发。一帧要 (80 + 30*24) * 1.25us = 1ms，
// 期间绝对不能改 RGB_buffur，也不能重新启动 DMA，否则第一位会被截断、整帧错位。
static volatile uint8_t s_busy = 0;

// 设置第 num 个灯的颜色 (不会点亮，只是把数据写进内存)
void WS2812_SetColor(uint8_t num, uint8_t r, uint8_t g, uint8_t b)
{
    if (num >= Led_Num) return; // 防越界

    // WS2812 是 GRB 顺序
    uint32_t color = ((uint32_t)g << 16) | ((uint32_t)r << 8) | b;

    // 指针偏移，跳过开头的复位电平
    uint16_t* p = RGB_buffur + Reste_Data + (num * Led_Data_Len);

    // 高位先发，将 24 位数据转换为 PWM 占空比
    for (uint8_t i = 0; i < 24; i++) {
        // 从最高位 (bit 23) 开始判断
        p[i] = (color & (0x800000 >> i)) ? Hight_Data : Low_Data;
    }
}

// 真正的“发射”函数，调用后灯才会亮
void WS2812_Show(void)
{
    if (s_busy) {
        return;             // 上一帧还没发完：直接放弃本次，绝不重启 DMA
    }
    s_busy = 1;

    // 启动 PWM DMA 发送整个数组
    // 长度 = 帧头复位 + 灯数量 * 24 + 帧尾复位
    if (HAL_TIM_PWM_Start_DMA(&htim1, TIM_CHANNEL_1,
                              (uint32_t *)RGB_buffur,
                              WS2812_BUF_LEN) != HAL_OK) {
        s_busy = 0;         // 启动失败（例如通道状态没释放），把标志还回去
    }
}

uint8_t WS2812_IsBusy(void)
{
    return s_busy;
}

// 传输完成回调：DMA 配的是 NORMAL 模式（发完即止），这里把 PWM-DMA 关掉收尾
void HAL_TIM_PWM_PulseFinishedCallback(TIM_HandleTypeDef *htim)
{
    if(htim == &htim1) {
        HAL_TIM_PWM_Stop_DMA(&htim1, TIM_CHANNEL_1);
        s_busy = 0;         // 释放，允许下一帧
    }
}