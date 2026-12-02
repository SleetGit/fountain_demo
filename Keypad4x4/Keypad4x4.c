/**
  * @file Keypad4x4.c
  * @brief 4×4 矩阵键盘驱动实现
  * @author SleetGit
  * @date 2026/12/02
  *
  * @note 引脚表写法参考 Balance_Car / calendar 工程的 keypad/button_port/botton_port.c；
  *       扫描与消抖状态机参考 library/keypad/matrix/keypad.c。
  */

#include "Keypad4x4.h"

/* ---------------- 引脚描述表 ----------------
 * 一行 / 一列一项，照 Balance_Car 的 KeyList[] 写法。
 * 引脚来自 CubeMX 生成的宏（main.h），改引脚只需要重新生成代码，这里不用动。
 */
typedef struct {
    GPIO_TypeDef *GPIOx;        // GPIO 组
    uint16_t      GPIO_Pin;     // 引脚号
} Keypad_Pin_Typedef;

/* 行：推挽输出，扫描时逐行拉低 */
static const Keypad_Pin_Typedef s_row[KEYPAD_ROW_COUNT] = {
    { KEY_ROW1_GPIO_Port, KEY_ROW1_Pin },
    { KEY_ROW2_GPIO_Port, KEY_ROW2_Pin },
    { KEY_ROW3_GPIO_Port, KEY_ROW3_Pin },
    { KEY_ROW4_GPIO_Port, KEY_ROW4_Pin },
};

/* 列：输入 + 内部上拉 */
static const Keypad_Pin_Typedef s_col[KEYPAD_COL_COUNT] = {
    { KEY_COL1_GPIO_Port, KEY_COL1_Pin },
    { KEY_COL2_GPIO_Port, KEY_COL2_Pin },
    { KEY_COL3_GPIO_Port, KEY_COL3_Pin },
    { KEY_COL4_GPIO_Port, KEY_COL4_Pin },
};

/* 行空闲 = 高电平；被扫描到的那一行拉低。
 * 列有内部上拉，所以没按键时读到 1；按下时该列被行拉住，读到 0。 */
#define KEYPAD_ROW_IDLE_LEVEL     GPIO_PIN_SET
#define KEYPAD_ROW_ACTIVE_LEVEL   GPIO_PIN_RESET

#define KEYPAD_COL_ACTIVE_LEVEL   GPIO_PIN_RESET      // 列读到低 = 按下

/* ---------------- 内部状态 ---------------- */
static uint8_t s_raw_last = 0;      // 上一次的原始扫描结果
static uint8_t s_raw_cnt  = 0;      // 原始结果连续相同的次数
static uint8_t s_stable   = 0;      // 消抖后的按下键
static uint8_t s_hold     = 0;      // 当前按住（= s_stable，留着便于阅读）

static uint8_t s_queue[KEYPAD_QUEUE_SIZE];
static uint8_t s_q_head = 0;        // 写入位置
static uint8_t s_q_tail = 0;        // 读取位置

/* ---------------- 内部函数 ---------------- */

/**
  * @brief 把 4 行都置成空闲电平（高）
  */
static void keypad_rows_idle(void)
{
    for (uint8_t i = 0; i < KEYPAD_ROW_COUNT; i++) {
        HAL_GPIO_WritePin(s_row[i].GPIOx, s_row[i].GPIO_Pin, KEYPAD_ROW_IDLE_LEVEL);
    }
}

/**
  * @brief 等列电平稳定
  * @note  内部上拉约 30–50 kΩ，杜邦线加按键约几十 pF，RC 大概 2–5 µs；
  *        这里空转约 5 µs（72 MHz 下 ~80 次循环）。只是微秒级，不占主循环。
  */
static void keypad_settle(void)
{
    for (volatile uint32_t i = 0; i < 80u; i++) {
        __NOP();
    }
}

/**
  * @brief 扫一遍键盘
  * @return 按下的键 1~16；0 = 没有键按下
  */
static uint8_t keypad_scan_once(void)
{
    uint8_t key = KEYPAD_KEY_NONE;

    for (uint8_t r = 0; (r < KEYPAD_ROW_COUNT) && (key == KEYPAD_KEY_NONE); r++) {
        keypad_rows_idle();                                   // 先全放开
        HAL_GPIO_WritePin(s_row[r].GPIOx, s_row[r].GPIO_Pin,
                          KEYPAD_ROW_ACTIVE_LEVEL);           // 再只拉低第 r 行
        keypad_settle();

        for (uint8_t c = 0; c < KEYPAD_COL_COUNT; c++) {
            if (HAL_GPIO_ReadPin(s_col[c].GPIOx, s_col[c].GPIO_Pin) == KEYPAD_COL_ACTIVE_LEVEL) {
                key = (uint8_t) (r * KEYPAD_COL_COUNT + c + 1u);   // 键值 1~16
                break;
            }
        }
    }

    keypad_rows_idle();       // 扫完恢复空闲，别一直把某一行拉着
    return key;
}

/**
  * @brief 按键事件入队（满了丢最老的，保证最新的按键不丢）
  */
static void keypad_push(uint8_t key)
{
    uint8_t next = (uint8_t) ((s_q_head + 1u) % KEYPAD_QUEUE_SIZE);

    if (next == s_q_tail) {
        s_q_tail = (uint8_t) ((s_q_tail + 1u) % KEYPAD_QUEUE_SIZE);
    }
    s_queue[s_q_head] = key;
    s_q_head = next;
}

/**
  * @brief 消抖状态机
  * @note  原始结果连续 KEYPAD_DEBOUNCE_SCANS 次相同才算稳定；
  *        稳定值从 0 变成某个键 → 记一次"新按下"并入队；
  *        稳定值变回 0 → 松开。
  */
static void keypad_debounce(uint8_t raw)
{
    if (raw != s_raw_last) {
        s_raw_last = raw;          // 结果变了，重新计数
        s_raw_cnt  = 0;
        return;
    }

    if (s_raw_cnt < KEYPAD_DEBOUNCE_SCANS) {
        s_raw_cnt++;
        if (s_raw_cnt < KEYPAD_DEBOUNCE_SCANS) {
            return;                // 还没稳够，继续等
        }
    }

    if (raw == s_stable) {
        return;                    // 和上次稳定值一样，什么也不用做
    }

    s_stable = raw;
    s_hold   = raw;
    if (raw != KEYPAD_KEY_NONE) {
        keypad_push(raw);          // 新按下（含从一个键直接换到另一个键）
    }
}

/* ---------------- 对外接口 ---------------- */

void Keypad_Init(void)
{
    s_raw_last = 0;
    s_raw_cnt  = 0;
    s_stable   = 0;
    s_hold     = 0;
    s_q_head   = 0;
    s_q_tail   = 0;

    keypad_rows_idle();            // 4 行置高，避免上电时误判
}

void Keypad_ScanTask(void)
{
    keypad_debounce(keypad_scan_once());
}

uint8_t Keypad_GetKey(void)
{
    uint8_t key;

    if (s_q_head == s_q_tail) {
        return KEYPAD_KEY_NONE;    // 队列空
    }

    key = s_queue[s_q_tail];
    s_q_tail = (uint8_t) ((s_q_tail + 1u) % KEYPAD_QUEUE_SIZE);
    return key;
}

uint8_t Keypad_GetHoldKey(void)
{
    return s_hold;
}

uint8_t Keypad_IsKeyDown(void)
{
    return (s_hold != KEYPAD_KEY_NONE) ? 1u : 0u;
}
