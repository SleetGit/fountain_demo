#ifndef WS2812_H
#define WS2812_H
#include "main.h"

#define Hight_Data    ( 64  )   // 1 码
#define Low_Data      ( 36  )   // 0 码
#define Reste_Data    ( 80  )   // 帧头复位长度 (80*1.25us = 100us > 50us，足够)
#define Tail_Data     ( 80  )   // 帧尾复位长度：保证最后一位是 1 时也能正常锁存
#define Led_Num       (  30  )   // WS2812 灯个数
#define Led_Data_Len  ( 24  )   // 单个灯 24 位

#define WS2812_BUF_LEN  (Reste_Data + Led_Num * Led_Data_Len + Tail_Data)

// 全局缓存数组，必须在这里声明，并且大小包含帧头复位 + 数据 + 帧尾复位
extern uint16_t RGB_buffur[WS2812_BUF_LEN];

// 设置某个灯的颜色 (num 从 0 开始)
void WS2812_SetColor(uint8_t num, uint8_t r, uint8_t g, uint8_t b);

// 将缓存里的数据发送给 WS2812
// 注意：一帧要 1ms 才发完，发完之前的调用会被直接丢弃（不会重启 DMA）
void WS2812_Show(void);

// 1 = 上一帧还在发；此时不要改 RGB_buffur
uint8_t WS2812_IsBusy(void);

#endif