# STM32 喷泉灯与实时时钟

STM32F103C8T6 控制 WS2812 灯带和水泵，在 OLED 上显示时间、电压与光照状态。默认演示中，灯带每秒切换一次颜色，水泵运行 5 秒后停 5 秒，循环往复。

[主程序](user_main/user_main.c) · [灯带驱动](WS2812/WS2812.c) · [水泵驱动](TB6612/) · [时钟驱动](DS1302/DS1302.c) · [PCB 与物料清单](PCB/) · [Keil 工程](MDK-ARM/fountain_demo.uvprojx)

## 1. 功能

| # | 功能 | 实现 |
|:--:|---|---|
| 1 | 实时时钟 | DS1302 三线位操作，每秒读一次，纽扣电池保时 |
| 2 | 电压采集 | PA0 / ADC1_IN0，64 点循环 DMA，每 2 秒取平均值 |
| 3 | 光强输入 | PA1 数字量，每 50 ms 采样 |
| 4 | OLED 显示 | SSD1306 128×64，I²C1 400 kHz，四行界面 |
| 5 | 运行指示 | PC13 LED，每 200 ms 翻转 |
| 6 | WS2812 灯带 | TIM1_CH1 PWM + DMA，30 颗，每 1 秒切换红/绿/蓝 |
| 7 | 水泵控制 | TB6612FNG + TIM3_CH1 20 kHz PWM，单向启停调速 |
| 8 | 串口收发 | USART2 115200 8N1，DMA 收发，非阻塞 |
| 9 | 4×4 键盘 | PB0–PB3 行 / PB4–PB7 列，10 ms 扫描，键值 1–16 |

## 2. 引脚

| 引脚 | 模式 | Label | 用途 |
|---|---|---|---|
| PA0 | ADC1_IN0 | `VOLT_ADC` | 电压采样 |
| PA1 | GPIO 输入 | `LIGHT_IN` | 光强 |
| PA2 | USART2_TX | `BT_TX` | 串口发送（接模块 RXD） |
| PA3 | USART2_RX | `BT_RX` | 串口接收（接模块 TXD） |
| PA4 | GPIO 输出 | `DS1302_SCLK` | 时钟 |
| PA5 | GPIO 输出/输入 | `DS1302_DAT` | 数据，需 4.7k–10k 上拉 |
| PA6 | TIM3_CH1 | `TB6612_PWMA` | 水泵 PWM |
| PA7 | GPIO 输出 | `DS1302_CE` | 片选 |
| PA8 | TIM1_CH1 | `WS2812_DIN` | 灯带数据 |
| PA13 / PA14 | SWD | — | 下载调试 |
| PB0–PB3 | GPIO 输出 | `KEY_ROW1`–`KEY_ROW4` | 键盘行 |
| PB4–PB7 | GPIO 输入上拉 | `KEY_COL1`–`KEY_COL4` | 键盘列 |
| PB8 / PB9 | I²C1 | `OLED_SCL` / `OLED_SDA` | OLED（I²C1 已重映射） |
| PB10 | GPIO 输出 | `TB6612_AIN2` | 方向 |
| PB11 | GPIO 输出 | `TB6612_AIN1` | 方向 |
| PB12 | GPIO 输出 | `TB6612_STBY` | 使能 |
| PC13 | GPIO 输出 | `LED_STATUS` | 板载 LED |
| PD0 / PD1 | HSE 8 MHz | — | 系统时钟 |

## 3. 接线

**OLED**：`GND`→GND、`VCC`→3.3V、`SCL`→PB8、`SDA`→PB9。

**DS1302**：`VCC`→3.3V、`GND`→GND、`CE`→PA7、`SCLK`→PA4、`DAT`→PA5。
需要 32.768 kHz 晶振（X1/X2）和纽扣电池（VCC1）。

**水泵（TB6612）**：

| 模块 | 接到 |
|---|---|
| `VM` | 泵电源（5/6/12V，单独供电） |
| `VCC` | 3.3V |
| `GND` | 公共地 |
| `STBY` | PB12 |
| `PWMA` | PA6 |
| `AIN1` | PB11 |
| `AIN2` | PB10 |
| `AO1`/`AO2` | 泵两根线（转向反了对调） |

**串口**：`TXD`→PA3、`RXD`→PA2、`GND`→GND（交叉）。

**WS2812**：`GND`→GND、`VDD`→5V、`DIN`→PA8。

## 4. 使用

### 改时间（两步烧录）

1. 改 `user_main.c` 里 `now_time` 初值，把 `DS1302_SET_TIME_ON_BOOT` 置 **1**，烧一次；
2. 改回 **0**，再烧一次。

> 该宏为 1 时每次复位都会重写时间，设好后务必改回 0。

### 串口

| 时机 | 内容 |
|---|---|
| 上电 | `=== fountain_demo ready \| USART2 115200 8N1 \| PA2=TX PA3=RX ===` |
| 每 500 ms | `23:38:05 V=3.301V L=1 F=0` |
| 收到数据 | `RX(5): hello` |
| 按键 | `KEY 7` |

> 上报周期由 [TIM4 回调](user_main/user_main.c) 中的 `TIM4_tick_ms % 500` 决定。当前代码定义了 `UART_REPORT_MS`，但没有用它设置周期。

### 键值

```
┌────┬────┬────┬────┐
│  1 │  2 │  3 │  4 │  PB0
│  5 │  6 │  7 │  8 │  PB1
│  9 │ 10 │ 11 │ 12 │  PB2
│ 13 │ 14 │ 15 │ 16 │  PB3
└────┴────┴────┴────┘
 PB4  PB5  PB6  PB7
```

### 可调参数

| 宏 | 位置 | 默认 | 作用 |
|---|---|---|---|
| `DS1302_SET_TIME_ON_BOOT` | user_main.c | `0` | 1 = 上电写时间 |
| `PUMP_CYCLE_DEMO` | user_main.c | `1` | 1 = 水泵 5s 转 / 5s 停 |
| `PUMP_CYCLE_DUTY` | user_main.c | `100` | 转速 % |
| `WS2812_BRIGHTNESS` | user_main.c | `64` | 灯带亮度 0–255 |
| `PUMP_ON_MS` / `PUMP_OFF_MS` | user_main.c | `5000` / `5000` | 水泵运行与停止时长（ms） |
| `DS1302_HALF_US` | DS1302.c | `10` | 位操作半周期 µs |
| `KEYPAD_DEBOUNCE_SCANS` | Keypad4x4.h | `2` | 消抖次数（×10 ms） |

## 5. 软件结构

```
fountain_demo/
├─ Core/            CubeMX 生成（只在 USER CODE 段内改）
├─ user_main/       主逻辑：初始化、run() 主循环、显示绘制、TIM4 回调
├─ DS1302/          实时时钟驱动
├─ TB6612/          水泵电机驱动
├─ WS2812/          PWM + DMA 时序合成
├─ OLED/            SSD1306 驱动 + 字库
├─ BT_uart/         串口收发（DMA + 空闲中断）
├─ Keypad4x4/       矩阵键盘扫描
├─ delay/           SysTick 延时
├─ PCB/             电路板工程和物料清单
└─ fountain_demo.ioc
```

`run()` 在每轮循环中依次检查各个定时标志。同一轮可以处理多个到期任务，随后读取按键事件和串口数据。

## 6. 关键参数

| 项 | 值 |
|---|---|
| 系统时钟 | HSE 8 MHz × 9 = 72 MHz |
| 系统节拍 | TIM4，1 ms |
| ADC | 12 位，64 点循环 DMA，2 秒平均 |
| I²C1 | 400 kHz，地址 0x78 |
| USART2 | 115200 8N1 |
| WS2812 | 800 kHz，T1H 0.889 µs / T0H 0.5 µs |
| TB6612 PWM | 20 kHz（ARR 3600−1） |
| DS1302 | 约 25 kHz 位操作 |

## 7. 已知问题

| 级别 | 问题 |
|:--:|---|
| 🟠 | WS2812 只能在换色时调用，`run()` 里反复调用会帧错位 |
| 🟡 | OLED 坐标硬编码，换字号或改文案会重叠 |
| 🟢 | `oledfont.h` 有 `-Wmissing-braces` 警告，不影响功能 |

## 8. 构建与烧录

[CubeMX 配置](fountain_demo.ioc) 对应 STM32F103C8T6。工程同时支持 **Keil MDK** 和 **CLion + CMake** 两套环境，源码共用。

### 8.1 Keil MDK（AC6）

打开 `MDK-ARM/fountain_demo.uvprojx`，F7 编译，F8 下载。

- 编译器 AC6（armclang），C11
- 自定义模块在 `Application/User/Modules` 组里（8 个 .c）
- 头文件路径已加：`delay / user_main / OLED/Inc / OLED/Src / WS2812 / DS1302 / TB6612 / BT_uart / Keypad4x4`

### 8.2 CLion + CMake（GCC）

按 [CMakeLists.txt](CMakeLists.txt) 的要求，使用 CMake 4.4 或更高版本，并将 Arm GNU 工具链加入 PATH。

```powershell
cd fountain_demo
cmake -B cmake-build-debug -DCMAKE_BUILD_TYPE=Debug
cmake --build cmake-build-debug -j
```

产物：`cmake-build-debug/fountain_demo.elf / .hex / .bin`

- **CLion**：选 `fountain_demo` 配置，Run/Debug 走 OpenOCD + `stm32f1xx.cfg`
- **命令行**：

```powershell
openocd -f interface/cmsis-dap.cfg -f target/stm32f1x.cfg `
  -c "program cmake-build-debug/fountain_demo.elf verify reset exit"
```

### 8.3 两套环境的差异

| 项 | Keil AC6 | GCC |
|---|---|---|
| 源文件列表 | `.uvprojx` 里显式列出 | `CMakeLists.txt` 里显式列出 |
| `Core/Src/syscalls.c`、`sysmem.c` | 不含 | 包含（newlib 需要） |
| 启动文件 | `MDK-ARM/startup_stm32f103xb.s` | `Core/Startup/startup_stm32f103c8tx.s` |
| ROM / RAM | 40.5 KB / 5.7 KB | 46.9 KB / 6.3 KB |
