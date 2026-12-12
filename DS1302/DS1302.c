/**
  * @file DS1302.c
  * @brief DS1302 三线实时时钟驱动
  * @author SleetGit
  * @date 2026/11/24
  */

#include "DS1302.h"
#include "delay.h"
#include <string.h>

// ---------------- 电平操作 ----------------
#define DS1302_CE_H()      HAL_GPIO_WritePin(DS1302_CE_PORT,   DS1302_CE_PIN,   GPIO_PIN_SET)
#define DS1302_CE_L()      HAL_GPIO_WritePin(DS1302_CE_PORT,   DS1302_CE_PIN,   GPIO_PIN_RESET)
#define DS1302_SCLK_H()    HAL_GPIO_WritePin(DS1302_SCLK_PORT, DS1302_SCLK_PIN, GPIO_PIN_SET)
#define DS1302_SCLK_L()    HAL_GPIO_WritePin(DS1302_SCLK_PORT, DS1302_SCLK_PIN, GPIO_PIN_RESET)
#define DS1302_DAT_H()     HAL_GPIO_WritePin(DS1302_DAT_PORT,  DS1302_DAT_PIN,  GPIO_PIN_SET)
#define DS1302_DAT_L()     HAL_GPIO_WritePin(DS1302_DAT_PORT,  DS1302_DAT_PIN,  GPIO_PIN_RESET)
#define DS1302_DAT_READ()  HAL_GPIO_ReadPin(DS1302_DAT_PORT,   DS1302_DAT_PIN)

// SCLK 半周期(us)：10 约 25kHz，长线/接触一般时用；线短可降到 1
#define DS1302_HALF_US     10

// DS1302 要求的三个传输间隔(us)
#define DS1302_T_CC_US     4    // CE 拉高 -> 第一个 SCLK
#define DS1302_T_CCH_US    4    // 最后一个 SCLK -> CE 拉低
#define DS1302_T_CWH_US    4    // CE 拉低 -> 下一次 CE 拉高

// 上一次成功读时间时用的原始寄存器值（秒/分/时/日/月/星期/年）
// 调试时直接拿这份，保证和 now_time 是同一时刻的数据，不会出现"两行不同步"
static uint8_t s_last_raw[7];

// ---------------- 内部函数声明 ----------------
static void    DS1302_DatOut(void);
static void    DS1302_DatIn(void);
static void    DS1302_WriteByte(uint8_t dat);
static uint8_t DS1302_ReadByte(void);
static void    DS1302_ReadRaw(uint8_t raw[7]);
static void    DS1302_RawToTime(const uint8_t raw[7], DS1302_Time_t *time);
static uint8_t DS1302_IsBcd(uint8_t val);
static uint8_t DS1302_IsRawValid(const uint8_t raw[7]);
static uint8_t DS1302_BcdToDec(uint8_t bcd);
static uint8_t DS1302_DecToBcd(uint8_t dec);

/**
  * @brief 把 DAT 切成推挽输出（写数据时用）
  */
static void DS1302_DatOut(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    GPIO_InitStruct.Pin   = DS1302_DAT_PIN;
    GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull  = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(DS1302_DAT_PORT, &GPIO_InitStruct);
}

/**
  * @brief 把 DAT 切成输入（读数据时用）
  */
static void DS1302_DatIn(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    GPIO_InitStruct.Pin  = DS1302_DAT_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    // 用内部上拉：读的时候虽然由 DS1302 主动驱动，但切换方向的那几微秒总线是浮空的，
    // 有上拉就能保证它是确定的"高"，不会浮出一个假的低电平被当成数据位收进来。
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(DS1302_DAT_PORT, &GPIO_InitStruct);
}

// 发一个字节，低位先发

static void DS1302_WriteByte(uint8_t dat)
{
    for (uint8_t i = 0; i < 8; i++) {
        if (dat & 0x01) {
            DS1302_DAT_H();
        } else {
            DS1302_DAT_L();
        }
        delay_us(DS1302_HALF_US);

        DS1302_SCLK_H();                    // 上升沿：DS1302 采样
        delay_us(DS1302_HALF_US);
        DS1302_SCLK_L();
        delay_us(DS1302_HALF_US);

        dat >>= 1;                          // 低位先发
    }
}

// 收一个字节，低位先收

static uint8_t DS1302_ReadByte(void)
{
    uint8_t dat = 0;

    for (uint8_t i = 0; i < 8; i++) {
            delay_us(DS1302_HALF_US);          // 下降沿之后数据才稳定

        if (DS1302_DAT_READ() == GPIO_PIN_SET) {
            dat |= 0x80;
        }

        DS1302_SCLK_H();                    // 给一个上升沿，DS1302 换下一位
        delay_us(DS1302_HALF_US);
        DS1302_SCLK_L();
        delay_us(DS1302_HALF_US);

        if (i < 7) {
            dat >>= 1;                      // 低位先收
        }
    }

    return dat;
}

/**
  * @brief BCD 转十进制
  */
static uint8_t DS1302_BcdToDec(uint8_t bcd)
{
    return (uint8_t)((bcd >> 4) * 10 + (bcd & 0x0F));
}

/**
  * @brief 十进制转 BCD
  */
static uint8_t DS1302_DecToBcd(uint8_t dec)
{
    return (uint8_t)(((dec / 10) << 4) | (dec % 10));
}

// 判断是否为合法 BCD
static uint8_t DS1302_IsBcd(uint8_t val)
{
    return (((val >> 4) <= 9) && ((val & 0x0F) <= 9)) ? 1 : 0;
}

// 检查 7 个原始字节是否合法。必须看半字节，0x1A 转成十进制是 20 看不出问题

static uint8_t DS1302_IsRawValid(const uint8_t raw[7])
{
    if (raw == NULL) return 0;

    if (DS1302_IsBcd(raw[0]) == 0 || raw[0] > 0x59) return 0;                   // 秒 00~59
    if (DS1302_IsBcd(raw[1]) == 0 || raw[1] > 0x59) return 0;                   // 分 00~59
    if (DS1302_IsBcd(raw[2]) == 0 || raw[2] > 0x23) return 0;                   // 时 00~23
    if (DS1302_IsBcd(raw[3]) == 0 || raw[3] < 0x01 || raw[3] > 0x31) return 0;  // 日 01~31
    if (DS1302_IsBcd(raw[4]) == 0 || raw[4] < 0x01 || raw[4] > 0x12) return 0;  // 月 01~12
    if (DS1302_IsBcd(raw[6]) == 0) return 0;                                    // 年 00~99

    // 星期(1~7)不参与判断：各家编号习惯不一样，不值得为了它把整个时间重写

    return 1;
}

/**
  * @brief 原始字节 -> 时间结构体
  */
static void DS1302_RawToTime(const uint8_t raw[7], DS1302_Time_t *time)
{
    time->second = DS1302_BcdToDec(raw[0]);
    time->minute = DS1302_BcdToDec(raw[1]);
    time->hour   = DS1302_BcdToDec(raw[2]);
    time->day    = DS1302_BcdToDec(raw[3]);
    time->month  = DS1302_BcdToDec(raw[4]);
    time->week   = DS1302_BcdToDec(raw[5]);
    time->year   = (uint16_t)(2000 + DS1302_BcdToDec(raw[6]));
}

// 读出 7 个原始字节，不做校验

static void DS1302_ReadRaw(uint8_t raw[7])
{
    raw[0] = DS1302_ReadReg(DS1302_REG_SEC)   & 0x7F;
    raw[1] = DS1302_ReadReg(DS1302_REG_MIN)   & 0x7F;
    raw[2] = DS1302_ReadReg(DS1302_REG_HOUR)  & 0x3F;
    raw[3] = DS1302_ReadReg(DS1302_REG_DATE)  & 0x3F;
    raw[4] = DS1302_ReadReg(DS1302_REG_MONTH) & 0x1F;
    raw[5] = DS1302_ReadReg(DS1302_REG_WEEK)  & 0x07;
    raw[6] = DS1302_ReadReg(DS1302_REG_YEAR);
}

// 配置三个 GPIO，驱动内部完成，不受 CubeMX 影响

void DS1302_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE();      // CE / SCLK / DAT 都在 GPIOA

    // CE 和 SCLK 一直是输出（分两次配，将来某个脚挪到别的端口也不用改这里）
    GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull  = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;

    GPIO_InitStruct.Pin = DS1302_CE_PIN;
    HAL_GPIO_Init(DS1302_CE_PORT, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = DS1302_SCLK_PIN;
    HAL_GPIO_Init(DS1302_SCLK_PORT, &GPIO_InitStruct);

    DS1302_CE_L();
    DS1302_SCLK_L();

    DS1302_DatOut();
    DS1302_DAT_H();

    memset(s_last_raw, 0, sizeof(s_last_raw));
}

// 写单个寄存器（addr 用 0x80 这类写地址，dat 为 BCD）

void DS1302_WriteReg(uint8_t addr, uint8_t dat)
{
    DS1302_DatOut();
    DS1302_CE_H();
    delay_us(DS1302_T_CC_US);

    DS1302_WriteByte(addr);     // 命令字节，bit0 = 0 表示写
    DS1302_WriteByte(dat);      // 数据字节

    delay_us(DS1302_T_CCH_US);
    DS1302_CE_L();

    // 两次传输之间 CE 必须保持低电平至少 tCWH，否则下一次写会被芯片忽略
    delay_us(DS1302_T_CWH_US);
}

// 读单个寄存器，返回原始 BCD

uint8_t DS1302_ReadReg(uint8_t addr)
{
    uint8_t dat;

    DS1302_DatOut();
    DS1302_CE_H();
    delay_us(DS1302_T_CC_US);

    DS1302_WriteByte((uint8_t)(addr | 0x01));   // 命令字节，bit0 = 1 表示读

    DS1302_DatIn();                             // 切成输入，把总线让给 DS1302
    dat = DS1302_ReadByte();

    delay_us(DS1302_T_CCH_US);
    DS1302_CE_L();
    DS1302_DatOut();

    delay_us(DS1302_T_CWH_US);

    return dat;
}

// 读完整时间。读两遍，秒和分一致才采用，避免跨进位时读到撕裂值

uint8_t DS1302_GetTime(DS1302_Time_t *time)
{
    uint8_t r1[7] = {0};
    uint8_t r2[7] = {0};

    if (time == NULL) return DS1302_ERR_UNSTABLE;

    for (uint8_t retry = 0; retry < 5; retry++) {
        DS1302_ReadRaw(r1);
        DS1302_ReadRaw(r2);

        // 两次读数之间没有发生进位，说明拿到的是稳定快照
        if (r1[0] == r2[0] && r1[1] == r2[1]) {
            DS1302_RawToTime(r2, time);
            memcpy(s_last_raw, r2, sizeof(s_last_raw));
            return DS1302_IsRawValid(r2) ? DS1302_OK : DS1302_ERR_BAD_BCD;
        }
    }

    // 三次都没读稳：先用最后一次，让显示不要卡死
    DS1302_RawToTime(r2, time);
    memcpy(s_last_raw, r2, sizeof(s_last_raw));
    return DS1302_ERR_UNSTABLE;
}

// 写完整时间并读回校验，0 = 成功

uint8_t DS1302_SetTime(const DS1302_Time_t *time)
{
    uint8_t raw[7] = {0};
    uint8_t sec_bcd;

    if (time == NULL) return 1;

    sec_bcd = (uint8_t)(DS1302_DecToBcd(time->second) & 0x7F);   // bit7 = CH，写 0 才起振

    DS1302_WriteReg(DS1302_REG_WP, 0x00);                        // 解除写保护

    DS1302_WriteReg(DS1302_REG_SEC,   sec_bcd);
    DS1302_WriteReg(DS1302_REG_MIN,   DS1302_DecToBcd(time->minute));
    DS1302_WriteReg(DS1302_REG_HOUR,  DS1302_DecToBcd(time->hour));   // bit7 = 0 -> 24 小时制
    DS1302_WriteReg(DS1302_REG_DATE,  DS1302_DecToBcd(time->day));
    DS1302_WriteReg(DS1302_REG_MONTH, DS1302_DecToBcd(time->month));
    DS1302_WriteReg(DS1302_REG_WEEK,  DS1302_DecToBcd(time->week));
    DS1302_WriteReg(DS1302_REG_YEAR,  DS1302_DecToBcd((uint8_t)(time->year % 100)));

    DS1302_WriteReg(DS1302_REG_WP, 0x80);                        // 重新上写保护

    // 读回校验：写不进去的话（比如 CE 虚焊），这里能立刻发现
    DS1302_ReadRaw(raw);

    if (DS1302_IsRawValid(raw) == 0) return 1;
    if (raw[0] != sec_bcd)                        return 1;
    if (raw[1] != DS1302_DecToBcd(time->minute))  return 1;
    if (raw[2] != DS1302_DecToBcd(time->hour))    return 1;

    return 0;
}

// 1 = 停振（刚上电或换过电池）

uint8_t DS1302_IsHalted(void)
{
    return (DS1302_ReadReg(DS1302_REG_SEC) & 0x80) ? 1 : 0;
}

// 取上次读数的原始字节：秒 分 时 日 月 星期 年

void DS1302_GetLastRaw(uint8_t raw[7])
{
    if (raw == NULL) return;
    memcpy(raw, s_last_raw, sizeof(s_last_raw));
}
