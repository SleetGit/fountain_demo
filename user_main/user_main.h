
#ifndef LJY_USER_MAIN_H
#define LJY_USER_MAIN_H

#ifdef __cplusplus
extern "C"
{
#endif
#include "stm32f1xx_hal.h"

int user_main();
void user_main_init();
void run();
void OLED_Updata_Voltage(void);
void OLED_Updata_light(void);
void OLED_Updata_Date(void);
void OLED_Updata_Time(void);
void OLED_Updata(void);
int  WS2812_Updata(uint8_t r, uint8_t g, uint8_t b);   // 发一帧颜色；0=已发起 1=上一帧还在发

#ifdef __cplusplus
}
#endif

#endif //LJY_USER_MAIN_H
