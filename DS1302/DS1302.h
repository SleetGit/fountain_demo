/**
  * @file DS1302.h
  * @brief DS1302 实时时钟驱动（三线位操作）
  * @author SleetGit
  * @date 2026/11/24
  * @note  CE=PA7、SCLK=PA4、DAT=PA5。需要 32.768kHz 晶振 + 纽扣电池。
  */
#ifndef __DS1302_H
#define __DS1302_H

#include "main.h"

// 引脚定义
#define DS1302_CE_PORT       GPIOA
#define DS1302_CE_PIN        GPIO_PIN_7

#define DS1302_SCLK_PORT     GPIOA
#define DS1302_SCLK_PIN      GPIO_PIN_4

#define DS1302_DAT_PORT      GPIOA
#define DS1302_DAT_PIN       GPIO_PIN_5

// 寄存器地址（bit0=1 为读，驱动内部处理）
#define DS1302_REG_SEC       0x80   // 秒，bit7 = CH 停振位
#define DS1302_REG_MIN       0x82   // 分
#define DS1302_REG_HOUR      0x84   // 时
#define DS1302_REG_DATE      0x86   // 日
#define DS1302_REG_MONTH     0x88   // 月
#define DS1302_REG_WEEK      0x8A   // 星期
#define DS1302_REG_YEAR      0x8C   // 年
#define DS1302_REG_WP        0x8E   // 写保护，bit7=1 保护

// 读时间状态码
#define DS1302_OK            0      // 稳定且合法
#define DS1302_ERR_UNSTABLE  1      // 连读不一致
#define DS1302_ERR_BAD_BCD   2      // 非法 BCD

typedef struct {
    uint16_t year;      // 2000 ~ 2099
    uint8_t  month;     // 1 ~ 12
    uint8_t  day;       // 1 ~ 31
    uint8_t  week;      // 1 ~ 7
    uint8_t  hour;      // 0 ~ 23
    uint8_t  minute;    // 0 ~ 59
    uint8_t  second;    // 0 ~ 59
} DS1302_Time_t;

void    DS1302_Init(void);                            // 配置三个 GPIO
uint8_t DS1302_SetTime(const DS1302_Time_t *time);    // 写时间并读回校验，0=成功
uint8_t DS1302_GetTime(DS1302_Time_t *time);          // 读时间，返回状态码
uint8_t DS1302_IsHalted(void);                        // 1 = 停振
void    DS1302_GetLastRaw(uint8_t raw[7]);            // 上次读数的原始字节
void    DS1302_WriteReg(uint8_t addr, uint8_t dat);   // 写寄存器（BCD）
uint8_t DS1302_ReadReg(uint8_t addr);                 // 读寄存器（BCD）

#endif
