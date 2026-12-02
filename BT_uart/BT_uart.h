/**
  * @file BT_uart.h
  * @brief USART2 串口收发：DMA 发送 + DMA/空闲中断接收，全程非阻塞
  * @author SleetGit
  * @date 2026/12/02
  *
  * @note 硬件：PA2 = TX、PA3 = RX，115200 8N1（蓝牙模块或 USB-TTL 都能直接用）
  *
  *       发送：HAL_UART_Transmit_DMA()，调用即返回，发完由 DMA 完成中断收尾。
  *             上一帧没发完时新的直接丢弃（返回 1）——绝不在主循环里等。
  *       接收：HAL_UARTEx_ReceiveToIdle_DMA()，对方发完、总线空闲时回调一次，
  *             不用事先知道对方要发多少字节，也不占 CPU。
  *
  *       所以串口和 OLED 刷新、水泵状态机可以共存，不会有谁把主循环卡住。
  */
#ifndef BT_UART_H
#define BT_UART_H

#include "main.h"
#include "usart.h"          // huart2

#define BT_RX_DMA_SIZE    64u    // DMA 接收落地区大小（一帧最长也就这么多）
#define BT_TX_BUF_SIZE    128u   // 发送缓冲：DMA 发送期间这块内存不能被改写

void     BT_Init(void);                                  // 挂上接收 DMA + 空闲中断

int      BT_Send(const void *data, uint16_t len);        // 0=已发起  1=忙(丢弃)  -1=参数错
int      BT_Printf(const char *fmt, ...);                // 同上，格式化发送

uint16_t BT_Read(uint8_t *out, uint16_t max);            // 取一帧；0 = 没有新数据
uint8_t  BT_TxBusy(void);                                // 1 = 上一帧还在发
uint32_t BT_RxFrames(void);                              // 累计收到的帧数

#endif /* BT_UART_H */
