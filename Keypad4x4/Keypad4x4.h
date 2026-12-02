/**
  * @file Keypad4x4.h
  * @brief 4×4 矩阵键盘驱动（非阻塞扫描、消抖、事件队列）
  * @author SleetGit
  * @date 2026/12/02
  *
  * @note 硬件（CubeMX 已配好，见 fountain_demo.ioc）：
  *         行 = PB0 / PB1 / PB2 / PB3   推挽输出
  *         列 = PB4 / PB5 / PB6 / PB7   输入 + 内部上拉
  *       扫描方式：逐行拉低，读 4 列；某列为低说明该行该列的键按下。
  *
  *       键值定义：从 1 开始，1 ~ 16
  *         +----+----+----+----+
  *         |  1 |  2 |  3 |  4 |     行1
  *         |  5 |  6 |  7 |  8 |     行2
  *         |  9 | 10 | 11 | 12 |     行3
  *         | 13 | 14 | 15 | 16 |     行4
  *         +----+----+----+----+
  *          列1  列2  列3  列4
  *
  *       用法：把 Keypad_ScanTask() 放进 10 ms 的节拍里，
  *             主循环用 Keypad_GetKey() 取"新按下的键"。
  */
#ifndef KEYPAD4X4_H
#define KEYPAD4X4_H

#include "main.h"

/* ---------------- 可调参数 ---------------- */
#define KEYPAD_ROW_COUNT       4u    // 行数（输出）
#define KEYPAD_COL_COUNT       4u    // 列数（输入）
#define KEYPAD_SCAN_MS         10u   // 扫描周期，由 TIM4 的 flag_10ms 提供
#define KEYPAD_DEBOUNCE_SCANS  2u    // 连续 2 次扫描（=20 ms）一致才算稳定
#define KEYPAD_QUEUE_SIZE      8u    // 按键事件队列长度（满了丢最老的）

#define KEYPAD_KEY_NONE        0u    // 无按键
#define KEYPAD_KEY_MIN         1u    // 最小键值
#define KEYPAD_KEY_MAX         (KEYPAD_ROW_COUNT * KEYPAD_COL_COUNT)   // 16

/* ---------------- 接口 ---------------- */
void    Keypad_Init(void);        // 复位状态，把 4 行置空闲电平
void    Keypad_ScanTask(void);    // 扫一次（每 KEYPAD_SCAN_MS 调一次）

uint8_t Keypad_GetKey(void);      // 取一个"新按下"的键 1~16；0 = 队列空
uint8_t Keypad_GetHoldKey(void);  // 当前正按住的键 1~16；0 = 没按
uint8_t Keypad_IsKeyDown(void);   // 1 = 有键按住

#endif /* KEYPAD4X4_H */
