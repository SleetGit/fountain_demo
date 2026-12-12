/**
  * @file BT_uart.c
  * @brief USART2 串口收发：DMA 发送 + DMA/空闲中断接收
  * @author SleetGit
  * @date 2026/12/02
  */

#include "BT_uart.h"

#include <string.h>
#include <stdarg.h>
#include <stdio.h>

static uint8_t  s_rx_dma[BT_RX_DMA_SIZE];        // DMA 落地区
static char     s_tx_buf[BT_TX_BUF_SIZE];        // 发送缓冲，DMA 期间不可改写

static uint8_t  s_frame[BT_RX_DMA_SIZE];         // 拷出来的一帧
static volatile uint16_t s_frame_len   = 0;
static volatile uint8_t  s_frame_ready = 0;      // 1 = 有一帧待取
static volatile uint8_t  s_tx_busy     = 0;      // 1 = DMA 正在发
static volatile uint32_t s_rx_frames   = 0;

// 重新挂上接收。空闲事件后 HAL 会停掉 DMA，必须重开；顺带关半传输中断
static void bt_rx_arm(UART_HandleTypeDef *huart)
{
    if (HAL_UARTEx_ReceiveToIdle_DMA(huart, s_rx_dma, BT_RX_DMA_SIZE) != HAL_OK) {
        return;
    }
    __HAL_DMA_DISABLE_IT(huart->hdmarx, DMA_IT_HT);
}

void BT_Init(void)
{
    s_frame_len   = 0;
    s_frame_ready = 0;
    s_tx_busy     = 0;
    s_rx_frames   = 0;

    bt_rx_arm(&huart2);
}

int BT_Send(const void *data, uint16_t len)
{
    if ((data == NULL) || (len == 0u) || (len > BT_TX_BUF_SIZE)) {
        return -1;
    }
    if (s_tx_busy) {
        return 1;                    // 上一帧没发完，丢弃
    }

    memcpy(s_tx_buf, data, len);
    s_tx_busy = 1;
    if (HAL_UART_Transmit_DMA(&huart2, (uint8_t *) s_tx_buf, len) != HAL_OK) {
        s_tx_busy = 0;
        return -1;
    }
    return 0;
}

int BT_Printf(const char *fmt, ...)
{
    va_list ap;
    int     len;

    if (fmt == NULL) {
        return -1;
    }
    if (s_tx_busy) {
        return 1;
    }

    va_start(ap, fmt);
    len = vsnprintf(s_tx_buf, BT_TX_BUF_SIZE, fmt, ap);
    va_end(ap);

    if (len <= 0) {
        return -1;
    }
    if (len >= (int) BT_TX_BUF_SIZE) {
        len = (int) BT_TX_BUF_SIZE - 1;      // 超长截断
    }

    s_tx_busy = 1;
    if (HAL_UART_Transmit_DMA(&huart2, (uint8_t *) s_tx_buf, (uint16_t) len) != HAL_OK) {
        s_tx_busy = 0;
        return -1;
    }
    return 0;
}

uint16_t BT_Read(uint8_t *out, uint16_t max)
{
    uint16_t n;

    if ((out == NULL) || (max == 0u) || (s_frame_ready == 0u)) {
        return 0;
    }

    __disable_irq();
    n = (s_frame_len < max) ? s_frame_len : max;
    memcpy(out, s_frame, n);
    s_frame_ready = 0;               // 只交付一次
    __enable_irq();

    return n;
}

uint8_t BT_TxBusy(void)
{
    return s_tx_busy;
}

uint32_t BT_RxFrames(void)
{
    return s_rx_frames;
}

/* -------- HAL 回调 -------- */

// 收到一帧（总线空闲或 DMA 收满）
void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size)
{
    if (huart->Instance != USART2) {
        return;
    }

    if ((Size > 0u) && (s_frame_ready == 0u)) {      // 上一帧没取走就丢
        uint16_t n = (Size < BT_RX_DMA_SIZE) ? Size : BT_RX_DMA_SIZE;
        memcpy(s_frame, s_rx_dma, n);
        s_frame_len   = n;
        s_frame_ready = 1;
        s_rx_frames++;
    }

    bt_rx_arm(huart);
}

// DMA 发送完成
void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART2) {
        s_tx_busy = 0;
    }
}

// 出错后重新挂接收，否则只能收到第一帧
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART2) {
        s_tx_busy = 0;
        bt_rx_arm(huart);
    }
}
