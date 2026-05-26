#ifndef TASK2_H
#define TASK2_H

#include "gd32f4xx.h"
#include "s2.h"
#include "e3.h"

/* S2 光照传感器地址 */
#define S2_BH1750_ADDRESS         0x46

/* E3 窗帘电机地址 */
#define E3_CURTAIN_ADDRESS        0x38

/* 按键定义（使用 S1 子板的 4 个按键） */
#define KEY_CURTAIN_OPEN_10       SW1   /* 按键1：窗帘开 10% */
#define KEY_CURTAIN_CLOSE_10      SW2   /* 按键2：窗帘关 10% */
#define KEY_EMERGENCY_STOP        SW3   /* 按键3：急停 */
#define KEY_AUTO_MODE             SW4   /* 按键4：环境自适应模式开关 */

/* 窗帘位置定义 */
#define CURTAIN_FULL_CLOSE        0
#define CURTAIN_FULL_OPEN         100
#define CURTAIN_MIDDLE            50

/* 光照阈值定义 */
#define LIGHT_THRESHOLD_DARK      50    /* 暗光阈值（手盖住） */
#define LIGHT_THRESHOLD_BRIGHT    500   /* 亮光阈值（手电筒） */

/* 模式定义 */
#define MODE_MANUAL               0
#define MODE_AUTO                 1

/* Task2 测试模式选择 */
#define TASK2_TEST_SCENARIO_LIGHT_ONLY   1
#define TASK2_TEST_SCENARIO_KEYS_AUTO    2

/* 默认编译为：按键 + 环境自适应模式 */
#define TASK2_TEST_SCENARIO              TASK2_TEST_SCENARIO_KEYS_AUTO

/* 函数声明 */
void timer3_init(void);
void delay_ms(uint16_t mstime);
uint16_t uart_print(uint32_t usart_periph, uint8_t *data, uint16_t len);
void debug_printf(uint32_t usart_periph, char *string);

#endif