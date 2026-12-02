/**
  * @file BT_uart.c
  * @brief USART2 串口收发实现（DMA 发送 + DMA/空闲中断接收）
  * @author SleetGit
  * @date 2026/12/02
  */

#include "BT_uart.h"

#include <string.h>
#include <stdarg.h>
#include <stdio.h>

static uint8_t  s_rx_dma[BT_RX_DMA_SIZE];        // DMA 直接往这里落数据
static char     s_tx_buf[BT_TX_BUF_SIZE];        // DMA 发送期间必须保持有效

static uint8_t  s_frame[BT_RX_DMA_SIZE];         // 从 DMA 区拷出来的一帧
static volatile uint16_t s_frame_len   = 0;
static volatile uint8_t  s_frame_ready = 0;      // 1 = 有一帧等着主循环取
static volatile uint8_t  s_tx_busy     = 0;      // 1 = DMA 正在发
static volatile uint32_t s_rx_frames   = 0;

/**
  * @brief 重新挂上接收
  * @note  空闲事件触发时 HAL 已经把 DMA 停掉、RxState 复位成 READY，
  *        所以必须在回调里重新调用一次 ReceiveToIdle，否则只能收到第一帧。
  *        顺便关掉半传输中断：不关的话一帧超过 BT_RX_DMA_SIZE/2 字节会被拆成两次回调。
  */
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
        return 1;                    // 上一帧还没发完：直接放弃，绝不等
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
        return 1;                    // 同上：忙就丢，不阻塞
    }

    va_start(ap, fmt);
    len = vsnprintf(s_tx_buf, BT_TX_BUF_SIZE, fmt, ap);
    va_end(ap);

    if (len <= 0) {
        return -1;
    }
    if (len >= (int) BT_TX_BUF_SIZE) {
        len = (int) BT_TX_BUF_SIZE - 1;      // 超长截断（vsnprintf 返回值是"想写多少"）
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

    __disable_irq();                 // 拷贝期间别让接收中断改 s_frame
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

/* ======================= HAL 回调 ======================= */

/**
  * @brief 收到一帧（总线空闲）或 DMA 收满
  * @param Size 本次收到的字节数
  */
void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size)
{
    if (huart->Instance != USART2) {
        return;
    }

    if ((Size > 0u) && (s_frame_ready == 0u)) {      // 上一帧还没被取走就先丢掉
        uint16_t n = (Size < BT_RX_DMA_SIZE) ? Size : BT_RX_DMA_SIZE;
        memcpy(s_frame, s_rx_dma, n);
        s_frame_len   = n;
        s_frame_ready = 1;
        s_rx_frames++;
    }

    bt_rx_arm(huart);                                // 必须重新武装
}

/**
  * @brief DMA 发送完成
  */
void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART2) {
        s_tx_busy = 0;
    }
}

/**
  * @brief 串口出错（溢出/噪声/帧错误）：清标志并重新挂上接收
  * @note  不处理的话出错后接收就停了，表现为"只能收到第一帧"
  */
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART2) {
        s_tx_busy = 0;
        bt_rx_arm(huart);
    }
}
