/**
  * @file user_main.c
  * @brief 用户主程序的入口文件
  * @author SleetGit
  * @date 2026/11/21
  */

#include "user_main.h"
#include "delay.h"
#include "tim.h"
#include "adc.h"
#include "driver_ssd1306.h"
#include "WS2812.h"
#include "DS1302.h"
#include "TB6612.h"
#include "BT_uart.h"
#include "Keypad4x4.h"

#define ADC_BUFFER_SIZE 64

uint32_t TIM4_tick_ms = 0;
volatile uint32_t voltage_mv = 0; // 2 秒平均电压，单位毫伏 (例如 3300 表示 3.300V)
uint16_t adc_dma_buffer[ADC_BUFFER_SIZE] = {0}; // DMA 接收缓冲区，存放 ADC 原始值
volatile uint32_t adc_sum   = 0;  // 2 秒窗口内累加的 ADC 原始值之和
volatile uint32_t adc_count = 0;  // 2 秒窗口内累加的样本个数
volatile uint32_t light = 0;
// 【要改时间就改这一行】字段顺序：年, 月, 日, 星期, 时, 分, 秒
//   · 当 DS1302_SET_TIME_ON_BOOT = 1 时，它就是"要写进芯片的时间"；
//   · 平时它是读回来之后的当前时间快照（OLED 显示的就是它）。
DS1302_Time_t now_time = {2026, 12, 11, 5, 23, 57, 0};
volatile uint8_t flag_1s = 0;                          // 1 秒到点标志（中断里置位，主循环清零）
volatile uint8_t flag_100ms = 0;                       // 100 ms 到点标志（中断里置位，主循环清零）
volatile uint8_t flag_500ms = 0;                       // 500 ms 到点标志（串口上报用）
volatile uint8_t flag_10ms = 0;                        // 10 ms 到点标志（键盘扫描用）

/* 串口上报周期：TIM4 的 1 ms 节拍数每累加到 UART_REPORT_MS 就置一次 flag_500ms
 * （标志名沿用了 500，实际周期由这个宏决定；注意 TIM4 计数在 2000 处归零） */
#define UART_REPORT_MS   1000u
uint8_t rtc_status = DS1302_OK;                        // DS1302_OK / DS1302_ERR_UNSTABLE / DS1302_ERR_BAD_BCD

/* ---------------- 【改时间就用这里，两步走】 ----------------
 *  1) 把下面宏改成 1，并把文件上方 now_time 那一行的初值改成你要的时间，烧录一次；
 *  2) 把宏改回 0，再烧录一次。
 *  之后就再也不写时间了，DS1302 自己走：
 *     · 板子不断电 -> 一直走；
 *     · 断电后   -> 靠纽扣电池保留，没电池就归零。
 *  平时保持 0 即可。
 * ------------------------------------------------------- */
#define DS1302_SET_TIME_ON_BOOT 0

/* ---------------- 水泵循环演示 ----------------
 *  PUMP_CYCLE_DEMO=1 时，水泵按“工作 PUMP_ON_MS → 停 PUMP_OFF_MS”无限循环。
 *  状态机由 flag_100ms 推进，不要改成 delay_ms（主循环一停，屏幕就冻结了）。
 * ------------------------------------------------------- */
#define PUMP_CYCLE_DEMO       1          // 1=开启循环演示  0=关闭
#define PUMP_CYCLE_DUTY       100        // 工作时的转速 0~100（%）
#define PUMP_ON_MS            5000u      // 每次工作多久（毫秒）
#define PUMP_OFF_MS           5000u      // 每次停止多久（毫秒）

/* ---------------- WS2812 灯带：每 1 秒换一种原色 ----------------
 *  灯带是 **5V** 供电：单通道满亮（255）时 30 颗约 600mA，
 *  三通道全白约 1.8A —— 板子的 5V 还要带水泵，撑不住。
 *  所以亮度压到 64（单色约 150mA）。觉得暗就往上加，建议不超过 128。
 * ---------------------------------------------------------------- */
#define WS2812_BRIGHTNESS     64u        // 0~255

/* 红 / 绿 / 蓝 三原色（顺序即切换顺序） */
static const uint8_t s_ws2812_rgb[3][3] = {
    { WS2812_BRIGHTNESS, 0u,                0u               },   // 红
    { 0u,                WS2812_BRIGHTNESS, 0u               },   // 绿
    { 0u,                0u,                WS2812_BRIGHTNESS },   // 蓝
};
static uint8_t s_ws2812_idx = 0;    // 当前颜色序号


/**
  * @brief 主程序入口函数，初始化按键检测和运行逻辑
  * @return int
  */
int user_main()
{
    user_main_init();
    while (1) {
        run();
    }

    return 0; // 死循环不会走到这里，仅用于消除 "control reaches end of non-void function" 警告
}

/**
  * @brief 水泵循环服务：工作 → 停止 → 工作 ……（非阻塞）
  * @note  由 run() 在 flag_100ms 到点时调用，用 100 ms 拍数计时；
  *        不使用 delay_ms，所以抽水期间 OLED 照常刷新。
  */
static void pump_100ms_tick(void)
{
#if PUMP_CYCLE_DEMO
    static uint8_t  state   = 0;    // 0=待启动 1=工作中 2=停止中
    static uint32_t elapsed = 0;    // 当前状态已持续的 100 ms 拍数

    switch (state) {
    case 0:
        TB6612_Start(PUMP_CYCLE_DUTY);
        elapsed = 0;
        state   = 1;
        break;

    case 1:                         // 工作中 → 停止
        elapsed++;
        if (elapsed >= PUMP_ON_MS / 100u) {
            TB6612_Stop();
            elapsed = 0;
            state   = 2;
        }
        break;

    case 2:                         // 停止中 → 工作
        elapsed++;
        if (elapsed >= PUMP_OFF_MS / 100u) {
            TB6612_Start(PUMP_CYCLE_DUTY);
            elapsed = 0;
            state   = 1;
        }
        break;

    default:
        state   = 0;
        elapsed = 0;
        break;
    }
#endif
}

void run()
{
    /* RTC：每秒同步一次（读一次约 6 ms，放中断里不合适） */
    if (flag_1s == 1) {
        flag_1s = 0;
        DS1302_Time_t fresh;
        uint8_t st = DS1302_GetTime(&fresh);
        rtc_status = st;
        if (st == DS1302_OK) {
            now_time = fresh;    // 读到坏数据就保持上次好值，屏上秒位显示 --
        }

        /* WS2812：每秒换一种原色（红 → 绿 → 蓝 → 红 ……）
         * 一帧只要 1ms，和 1 秒的节拍差三个数量级，不会忙；
         * 万一真的在忙（返回值 1），这次就不推进序号，下一秒发同一个颜色。 */
        {
            uint8_t next = (uint8_t) ((s_ws2812_idx + 1u) % 3u);

            if (WS2812_Updata(s_ws2812_rgb[next][0],
                              s_ws2812_rgb[next][1],
                              s_ws2812_rgb[next][2]) == 0) {
                s_ws2812_idx = next;
            }
        }
    }

    /* 屏幕：TIM4 每 100 ms 置一次 flag_100ms，主循环轮询到就刷一帧。 */
    if (flag_100ms == 1) {
        flag_100ms = 0;
        OLED_Updata();          // 先刷屏，再动电机
        pump_100ms_tick();
    }

    /* 串口：TIM4 每 500 ms 置一次 flag_500ms，这里投递一帧状态。
     * BT_Printf 内部是 DMA 发送，调用即返回；上一帧没发完就直接丢弃，
     * 所以主循环不会被串口拖慢，OLED 也不会卡。 */
    if (flag_500ms == 1) {
        flag_500ms = 0;
        (void) BT_Printf("%02u:%02u:%02u V=%u.%03uV L=%u F=%lu\r\n",
                         (unsigned) now_time.hour,
                         (unsigned) now_time.minute,
                         (unsigned) now_time.second,
                         (unsigned) (voltage_mv / 1000u),
                         (unsigned) (voltage_mv % 1000u),
                         (unsigned) light,
                         (unsigned long) BT_RxFrames());
    }

    /* 键盘：TIM4 每 10 ms 置一次 flag_10ms，扫一次（内部含 20 ms 消抖） */
    if (flag_10ms == 1) {
        flag_10ms = 0;
        Keypad_ScanTask();
    }

    /* 键盘事件：取到"新按下的键"就通过串口报一下（1~16） */
    {
        uint8_t key = Keypad_GetKey();
        if (key != KEYPAD_KEY_NONE) {
            (void) BT_Printf("KEY %u\r\n", (unsigned) key);
        }
    }

    /* 串口接收：收到什么就回什么（同样走 DMA，不阻塞） */
    {
        uint8_t  rx[BT_RX_DMA_SIZE];
        uint16_t n = BT_Read(rx, (uint16_t) (sizeof(rx) - 1u));
        if (n > 0u) {
            rx[n] = '\0';
            (void) BT_Printf("RX(%u): %s\r\n", (unsigned) n, (const char *) rx);
        }
    }
}
/**
 * @brief  更新 WS2812 灯带为指定颜色（全部 30 颗同色）
 * @param  r/g/b 0~255
 * @return 0 = 已发起一帧；1 = 上一帧还没发完，本次跳过
 *
 * @note   灯带内部锁存，不断电就一直保持最后一帧；
 *         要真正熄灭必须发全 0 再 Show() 一次。
 *
 *         ★ 一帧要 1ms 才发完，期间不能改 RGB_buffur、也不能重启 DMA，
 *           否则第一位被截断、整帧错位，表现就是灯乱闪/颜色错乱。
 *           所以这里先判忙，忙就整帧跳过（下次再发）。
 */
int WS2812_Updata(uint8_t r, uint8_t g, uint8_t b)
{
    if (WS2812_IsBusy()) {
        return 1;                // 正在发：此刻改 RGB_buffur 会把这一帧搞坏
    }
    for (uint8_t i = 0; i < Led_Num; i++) {   // 灯数改 WS2812.h 的 Led_Num
        WS2812_SetColor(i, r, g, b);
    }
    WS2812_Show();
    return 0;
}

void OLED_Updata(void)
{
    OLED_Clear(0x00);
    OLED_Updata_Voltage();
    OLED_Updata_light();
    OLED_Updata_Date();
    OLED_Updata_Time();
    OLED_Refresh_Gram();
}
void OLED_Updata_Voltage(void)
{
    // 1. 拆分整数和小数（保留两位小数）
    uint32_t int_part = voltage_mv / 1000;
    uint32_t dec_part = (voltage_mv % 1000) / 10;

    OLED_DrawStr(0, 0, "Voltage:", MEDIUM, 0);
    OLED_DrawNum(63, 0, int_part, MEDIUM, 0);
    OLED_DrawChar(63 + 9, 0, '.', MEDIUM, 0);
    OLED_DrawNum0(63 + 14, 0, dec_part, MEDIUM, 0);
}
void OLED_Updata_light(void)
{
    OLED_DrawStr(0, 16, "Light:", MEDIUM, 0);
    OLED_DrawNum(48, 16, light, MEDIUM, 0);
}
/**
 * @brief  显示日期行：Date:26-11-24
 * @note   MEDIUM 字体 8 像素宽，"Date:" 占 x=0~39，
 *         后面三组两位数字落在 48 / 72 / 96，分隔符在 64 / 88，总宽 112 < 128
 */
void OLED_Updata_Date(void)
{
    OLED_DrawStr(0, 32, "Date:", MEDIUM, 0);
    OLED_DrawNum0(48, 32, now_time.year % 100, MEDIUM, 0);
    OLED_DrawChar(64, 32, '-', MEDIUM, 0);
    OLED_DrawNum0(72, 32, now_time.month, MEDIUM, 0);
    OLED_DrawChar(88, 32, '-', MEDIUM, 0);
    OLED_DrawNum0(96, 32, now_time.day, MEDIUM, 0);
}
/**
 * @brief  显示时间行：Time:18:05:30
 * @note   秒位同时兼任状态指示：
 *           正常        -> 显示秒数
 *           -- (不稳定) -> 连读三次都不一致，总线接触不良
 *           ## (非法BCD) -> 芯片里是坏 BCD，计数器已经失效
 */
void OLED_Updata_Time(void)
{
    OLED_DrawStr(0, 48, "Time:", MEDIUM, 0);
    OLED_DrawNum0(48, 48, now_time.hour, MEDIUM, 0);
    OLED_DrawChar(64, 48, ':', MEDIUM, 0);
    OLED_DrawNum0(72, 48, now_time.minute, MEDIUM, 0);
    OLED_DrawChar(88, 48, ':', MEDIUM, 0);

    if (rtc_status == DS1302_OK) {
        OLED_DrawNum0(96, 48, now_time.second, MEDIUM, 0);
    } else if (rtc_status == DS1302_ERR_UNSTABLE) {
        OLED_DrawChar(96, 48, '-', MEDIUM, 0);
        OLED_DrawChar(104, 48, '-', MEDIUM, 0);
    } else {
        OLED_DrawChar(96, 48, '#', MEDIUM, 0);
        OLED_DrawChar(104, 48, '#', MEDIUM, 0);
    }
}

void user_main_init()
{
    HAL_TIM_Base_Start_IT(&htim4);
    OLED_Init();
    delay_init(72);              // DS1302 位操作延时依赖它，必须排在 DS1302_Init() 之前

    // ---------------- DS1302 实时时钟 ----------------
    DS1302_Init();

#if DS1302_SET_TIME_ON_BOOT
    /* 必须先写后读：下面的 GetTime 会把 now_time 覆盖掉 */
    (void)DS1302_SetTime(&now_time);   // 内部读回校验，写不进去屏上秒位显示 ##
#endif

    rtc_status = DS1302_GetTime(&now_time);   // 开机先读一次，避免首屏空值

    // ---------------- 水泵（TB6612，单方向） ----------------
    TB6612_Init();                 // 引脚与 TIM3 由 CubeMX 生成，这里只启 PWM 并保持停机

    // ---------------- 串口（USART2，DMA 收发） ----------------
    BT_Init();                     // 挂上接收 DMA + 空闲中断
    /* 上电发一次。此刻 TX 一定空闲，所以这条一定能发出去；
     * 之后再发要等上一帧发完（DMA），否则 BT_Printf 返回 1 丢弃。 */
    (void) BT_Printf("\r\n=== fountain_demo ready | USART2 115200 8N1 | PA2=TX PA3=RX ===\r\n");

    // ---------------- 4×4 矩阵键盘 ----------------
    Keypad_Init();                 // 行置空闲电平；扫描由 flag_10ms 驱动

    // ---------------- WS2812 灯带 ----------------
    /* 上电先亮第一种颜色（红），之后每 1 秒由 flag_1s 换色。
     * 注意不要放进 run() 无条件调用：一帧 1ms 发不完，反复调用会导致帧错位。 */
    (void) WS2812_Updata(s_ws2812_rgb[0][0], s_ws2812_rgb[0][1], s_ws2812_rgb[0][2]);

    HAL_ADCEx_Calibration_Start(&hadc1);
    HAL_ADC_Start_DMA(&hadc1, (uint32_t *) adc_dma_buffer, ADC_BUFFER_SIZE);
}

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if (htim == &htim4) {
        TIM4_tick_ms++;

        if (TIM4_tick_ms % 10 == 0) {
            /* 每 10 ms 把 64 点的 DMA 缓冲区整个累加一次。
             * 2 秒窗口内一共累加 200 次 × 64 = 12800 个样本，
             * 最大 12800 × 4095 ≈ 5.2e7，uint32_t 装得下。 */
            for (int i = 0; i < ADC_BUFFER_SIZE; i++) {
                adc_sum += adc_dma_buffer[i];
            }
            adc_count += ADC_BUFFER_SIZE;
            flag_10ms = 1;         // 键盘扫描 10 ms 一拍
        }

        if (TIM4_tick_ms % 50 == 0) {
            if (HAL_GPIO_ReadPin(LIGHT_IN_GPIO_Port, LIGHT_IN_Pin) == GPIO_PIN_SET) {
                light = 1;
            } else {
                light = 0;
            }
        }

        if (TIM4_tick_ms % 100 == 0) {
            flag_100ms = 1;        // 刷屏要 ~25 ms 阻塞 I2C，交给主循环做
        }

        if (TIM4_tick_ms % UART_REPORT_MS == 0) {
            flag_500ms = 1;        // 串口上报：主循环里 DMA 发送，不阻塞
        }

        if (TIM4_tick_ms % 200 == 0) {
            HAL_GPIO_TogglePin(GPIOC,GPIO_PIN_13);
        }

        if (TIM4_tick_ms % 1000 == 0) {
            flag_1s = 1;                               // 通知主循环去读 RTC
        }

        /* 每 2 秒结算一次：取整个窗口内所有样本的算术平均。
         *   平均 = adc_sum / adc_count
         *   电压 = 平均 × 3300mV / 4095
         * 平均比"取峰值"稳定得多：峰值会被个别尖峰（电机换向、电源毛刺）带偏，
         * 而算术平均能把这些抵消掉。加了四舍五入，避免整数除法一直向下截断。 */
        if (TIM4_tick_ms >= 2000) {
            if (adc_count > 0u) {
                uint32_t avg = (adc_sum + adc_count / 2u) / adc_count;
                voltage_mv = (avg * 3300u + 2047u) / 4095u;
            }
            adc_sum      = 0;
            adc_count    = 0;
            TIM4_tick_ms = 0;      // 计数归零：防溢出，同时固定取模循环点
        }
    }
}
