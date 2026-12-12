/**
  * @file BT_uart.h
  * @brief USART2 串口收发，DMA 发送 + DMA/空闲中断接收
  * @author SleetGit
  * @date 2026/12/02
  * @note  PA2 = TX、PA3 = RX，115200 8N1。发送忙时新帧丢弃，不等待。
  */
#ifndef BT_UART_H
#define BT_UART_H

#include "main.h"
#include "usart.h"          // huart2

#define BT_RX_DMA_SIZE    64u    // DMA 接收缓冲区
#define BT_TX_BUF_SIZE    128u   // 发送缓冲，DMA 期间不可改写

void     BT_Init(void);                                  // 挂接收 DMA + 空闲中断

int      BT_Send(const void *data, uint16_t len);        // 0=已发起 1=忙 -1=参数错
int      BT_Printf(const char *fmt, ...);                // 同上，格式化发送

uint16_t BT_Read(uint8_t *out, uint16_t max);            // 取一帧，0=无数据
uint8_t  BT_TxBusy(void);                                // 1=上一帧还在发
uint32_t BT_RxFrames(void);                              // 累计帧数

#endif /* BT_UART_H */
