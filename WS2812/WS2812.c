#include "WS2812.h"
#include "tim.h"

// 布局：[0..79] 帧头复位 | [80..799] 30 灯数据 | [800..879] 帧尾复位
uint16_t RGB_buffur[WS2812_BUF_LEN] = { 0 };

// 1 = 上一帧还在发，此时不能改缓冲区、不能重启 DMA
static volatile uint8_t s_busy = 0;

// 设置第 num 个灯的颜色，只写内存不点亮
void WS2812_SetColor(uint8_t num, uint8_t r, uint8_t g, uint8_t b)
{
    if (num >= Led_Num) return;

    // GRB 顺序
    uint32_t color = ((uint32_t)g << 16) | ((uint32_t)r << 8) | b;

    // 跳过帧头复位
    uint16_t* p = RGB_buffur + Reste_Data + (num * Led_Data_Len);

    // 高位先发，转成占空比
    for (uint8_t i = 0; i < 24; i++) {
        p[i] = (color & (0x800000 >> i)) ? Hight_Data : Low_Data;
    }
}

// 发一帧，忙则跳过
void WS2812_Show(void)
{
    if (s_busy) {
        return;
    }
    s_busy = 1;

    if (HAL_TIM_PWM_Start_DMA(&htim1, TIM_CHANNEL_1,
                              (uint32_t *)RGB_buffur,
                              WS2812_BUF_LEN) != HAL_OK) {
        s_busy = 0;
    }
}

uint8_t WS2812_IsBusy(void)
{
    return s_busy;
}

// DMA 完成：关 PWM-DMA 收尾
void HAL_TIM_PWM_PulseFinishedCallback(TIM_HandleTypeDef *htim)
{
    if(htim == &htim1) {
        HAL_TIM_PWM_Stop_DMA(&htim1, TIM_CHANNEL_1);
        s_busy = 0;
    }
}
