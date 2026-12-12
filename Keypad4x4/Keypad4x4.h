/**
  * @file Keypad4x4.h
  * @brief 4×4 矩阵键盘（非阻塞扫描、消抖、事件队列）
  * @author SleetGit
  * @date 2026/12/02
  * @note  行 PB0–PB3 输出，列 PB4–PB7 输入上拉。逐行拉低读列，键值 1~16。
  */
#ifndef KEYPAD4X4_H
#define KEYPAD4X4_H

#include "main.h"

#define KEYPAD_ROW_COUNT       4u    // 行数
#define KEYPAD_COL_COUNT       4u    // 列数
#define KEYPAD_SCAN_MS         10u   // 扫描周期
#define KEYPAD_DEBOUNCE_SCANS  2u    // 连续 2 次一致才算稳定（20 ms）
#define KEYPAD_QUEUE_SIZE      8u    // 事件队列，满了丢最老的

#define KEYPAD_KEY_NONE        0u    // 无按键
#define KEYPAD_KEY_MIN         1u
#define KEYPAD_KEY_MAX         (KEYPAD_ROW_COUNT * KEYPAD_COL_COUNT)   // 16

void    Keypad_Init(void);        // 4 行置空闲电平
void    Keypad_ScanTask(void);    // 扫一次，每 10 ms 调一次

uint8_t Keypad_GetKey(void);      // 取新按下的键 1~16，0=无
uint8_t Keypad_GetHoldKey(void);  // 当前按住的键 1~16，0=没按
uint8_t Keypad_IsKeyDown(void);   // 1 = 有键按住

#endif /* KEYPAD4X4_H */
