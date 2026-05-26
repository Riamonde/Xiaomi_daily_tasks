/*************************************************************************************************************
功能：     使用 S1 按键面板多个按键控制 E1 灯、E2 风扇和 E3 窗帘
版本：     2026-5-12 V1.1
修改记录：扩展为多按键多执行器控制，去掉阻塞式闪烁逻辑
作者：     Assistant
文件格式：GB2312
*************************************************************************************************************/

#include "gd32f4xx.h"
#include "gd32f470z_eval.h"
#include "i2c.h"
#include "s1.h"
#include "e1.h"

/* E2 风扇子板 */
#define E2_PCA9685_ADDRESS         0xC8
#define E2_PCA9685_MODE1           0x00
#define E2_LED0_ON_L               0x06
#define E2_LED0_ON_H               0x07
#define E2_LED0_OFF_L              0x08
#define E2_LED0_OFF_H              0x09
#define E2_ALL_LED_ON_L            0xFA
#define E2_ALL_LED_ON_H            0xFB
#define E2_ALL_LED_OFF_L           0xFC
#define E2_ALL_LED_OFF_H           0xFD

/* E3 窗帘子板 */
#define E3_CURTAIN_ADDRESS         0x38
#define E3_POSITION_REG            0x03

#define LIGHT_OFF                  0
#define LIGHT_ON                   1

#define FAN_OFF                    0
#define FAN_ON                     1

#define CURTAIN_CLOSE              0
#define CURTAIN_OPEN               100

#define COLOR_WHITE                0
#define COLOR_RED                  1
#define COLOR_GREEN                2
#define COLOR_BLUE                 3

typedef struct
{
    uint8_t red;
    uint8_t green;
    uint8_t blue;
} rgb_color_def;

static const rgb_color_def light_colors[] =
{
    {150, 150, 150},
    {150,   0,   0},
    {  0, 150,   0},
    {  0,   0, 150}
};

static const uint8_t fan_speeds[] = {20, 50, 90};

/* 定时器相关变量 */
static volatile uint16_t time_count = 0;
static volatile uint8_t second_flag = 0;

/* S1 / E1 / E2 / E3 设备地址 */
static i2c_addr_def s1_key_addr;
static i2c_addr_def e1_led_addr;
static i2c_addr_def e2_fan_addr;
static i2c_addr_def e3_curtain_addr;

/* 按键值和设备状态 */
static uint8_t key_value;
static uint8_t led_state = LIGHT_OFF;
static uint8_t light_color = COLOR_WHITE;
static uint8_t fan_state = FAN_OFF;
static uint8_t fan_speed_index = 0;
static uint8_t curtain_open = CURTAIN_CLOSE;
static uint8_t last_key_value = SWN;
static uint8_t s1_missing_safe_applied = 0;

/* 函数声明 */
static void timer3_init(void);
static i2c_addr_def board_address_poll_range(uint8_t address);
static void e2_fan_init(uint32_t i2c_periph, uint8_t i2c_addr);
static void e2_fan_set(uint32_t i2c_periph, uint8_t i2c_addr, uint8_t enable, uint8_t speed_index);
static void e3_curtain_set(uint32_t i2c_periph, uint8_t i2c_addr, uint8_t open);
static void light_apply_state(void);
static void fan_apply_state(void);

/*==========================================================================
 * 轮询指定地址所在 I2C 总线
 *==========================================================================*/
static i2c_addr_def board_address_poll_range(uint8_t address)
{
    i2c_addr_def board_addr;
    uint8_t i;

    board_addr.flag = 0;

    for(i = 0; i < 4; i++)
    {
        if(i2c_addr_poll(I2C0, (uint8_t)(address + i * 2)))
        {
            board_addr.periph = I2C0;
            board_addr.addr = (uint8_t)(address + i * 2);
            board_addr.flag = 1;
            break;
        }

        if(i2c_addr_poll(I2C1, (uint8_t)(address + i * 2)))
        {
            board_addr.periph = I2C1;
            board_addr.addr = (uint8_t)(address + i * 2);
            board_addr.flag = 1;
            break;
        }
    }

    return board_addr;
}

/*==========================================================================
 * E2 风扇初始化：MODE1 复位，并关闭全部 PWM 输出
 *==========================================================================*/
static void e2_fan_init(uint32_t i2c_periph, uint8_t i2c_addr)
{
    i2c_delay_byte_write(i2c_periph, i2c_addr, E2_PCA9685_MODE1, 0x00);
    i2c_byte_write(i2c_periph, i2c_addr, E2_ALL_LED_ON_L, 0x00);
    i2c_byte_write(i2c_periph, i2c_addr, E2_ALL_LED_ON_H, 0x00);
    i2c_byte_write(i2c_periph, i2c_addr, E2_ALL_LED_OFF_L, 0x00);
    i2c_byte_write(i2c_periph, i2c_addr, E2_ALL_LED_OFF_H, 0x10);
}

/*==========================================================================
 * E2 风扇控制：enable=0 关闭，enable=1 按 speed_index 选择档位
 *==========================================================================*/
static void e2_fan_set(uint32_t i2c_periph, uint8_t i2c_addr, uint8_t enable, uint8_t speed_index)
{
    uint16_t off;

    if(enable == FAN_OFF)
    {
        i2c_byte_write(i2c_periph, i2c_addr, E2_ALL_LED_ON_L, 0x00);
        i2c_byte_write(i2c_periph, i2c_addr, E2_ALL_LED_ON_H, 0x00);
        i2c_byte_write(i2c_periph, i2c_addr, E2_ALL_LED_OFF_L, 0x00);
        i2c_byte_write(i2c_periph, i2c_addr, E2_ALL_LED_OFF_H, 0x10);
        return;
    }

    if(speed_index >= (sizeof(fan_speeds) / sizeof(fan_speeds[0])))
    {
        speed_index = 0;
    }

    off = (uint16_t)(0x0FFF * fan_speeds[speed_index] / 100);
    i2c_delay_byte_write(i2c_periph, i2c_addr, E2_LED0_ON_L, 0x00);
    i2c_delay_byte_write(i2c_periph, i2c_addr, E2_LED0_ON_H, 0x00);
    i2c_delay_byte_write(i2c_periph, i2c_addr, E2_LED0_OFF_L, (uint8_t)(off & 0xFF));
    i2c_delay_byte_write(i2c_periph, i2c_addr, E2_LED0_OFF_H, (uint8_t)(off >> 8));
}

/*==========================================================================
 * E3 窗帘控制：写入目标开度 0~100
 *==========================================================================*/
static void e3_curtain_set(uint32_t i2c_periph, uint8_t i2c_addr, uint8_t open)
{
    uint8_t position = open ? CURTAIN_OPEN : CURTAIN_CLOSE;

    i2c_byte_write(i2c_periph, i2c_addr, E3_POSITION_REG, position);
}

/*==========================================================================
 * E1 灯控制：根据当前状态刷新颜色/开关
 *==========================================================================*/
static void light_apply_state(void)
{
    if(e1_led_addr.flag == 0)
    {
        return;
    }

    if(led_state == LIGHT_OFF)
    {
        e1_rgb_control(e1_led_addr.periph, e1_led_addr.addr, 0, 0, 0);
        return;
    }

    e1_rgb_control(
        e1_led_addr.periph,
        e1_led_addr.addr,
        light_colors[light_color].red,
        light_colors[light_color].green,
        light_colors[light_color].blue);
}

/*==========================================================================
 * E2 风扇控制：按当前开关和档位刷新输出
 *==========================================================================*/
static void fan_apply_state(void)
{
    if(e2_fan_addr.flag == 0)
    {
        return;
    }

    e2_fan_set(e2_fan_addr.periph, e2_fan_addr.addr, fan_state, fan_speed_index);
}

/*==========================================================================
 * 主函数
 *==========================================================================*/
int main(void)
{
    nvic_priority_group_set(NVIC_PRIGROUP_PRE4_SUB0);
    gd_eval_com_init(EVAL_COM0);

    timer3_init();
    init_i2c();

    /* 初始化子板 */
    s1_key_addr = s1_init(HT16K33_ADDRESS_S1);
    e1_led_addr = e1_init(PCA9685_ADDRESS_E1);
    e2_fan_addr = board_address_poll_range(E2_PCA9685_ADDRESS);
    e3_curtain_addr = board_address_poll_range(E3_CURTAIN_ADDRESS);

    if(e2_fan_addr.flag)
    {
        e2_fan_init(e2_fan_addr.periph, e2_fan_addr.addr);
    }

    /* 默认状态：灯灭、风扇停、窗帘保持不动作 */
    led_state = LIGHT_OFF;
    light_color = COLOR_WHITE;
    fan_state = FAN_OFF;
    fan_speed_index = 0;
    curtain_open = CURTAIN_CLOSE;

    light_apply_state();
    fan_apply_state();

    while(1)
    {
        if(second_flag)
        {
            second_flag = 0;

            if(s1_key_addr.flag)
            {
                s1_missing_safe_applied = 0;
                key_value = s1_key_scan(s1_key_addr.periph, s1_key_addr.addr);

                if(key_value != SWN && last_key_value == SWN)
                {
                    switch(key_value)
                    {
                        case SW1:
                            led_state = !led_state;
                            light_apply_state();
                            break;

                        case SW2:
                            light_color++;
                            if(light_color > COLOR_BLUE)
                            {
                                light_color = COLOR_WHITE;
                            }
                            light_apply_state();
                            break;

                        case SW3:
                            fan_state = !fan_state;
                            fan_apply_state();
                            break;

                        case SW4:
                            fan_speed_index++;
                            if(fan_speed_index >= (sizeof(fan_speeds) / sizeof(fan_speeds[0])))
                            {
                                fan_speed_index = 0;
                            }
                            fan_apply_state();
                            break;

                        case SW5:
                            curtain_open = !curtain_open;
                            if(e3_curtain_addr.flag)
                            {
                                e3_curtain_set(e3_curtain_addr.periph, e3_curtain_addr.addr, curtain_open);
                            }
                            break;

                        default:
                            break;
                    }
                }

                last_key_value = key_value;
            }
            else
            {
                last_key_value = SWN;

                if(s1_missing_safe_applied == 0)
                {
                    led_state = LIGHT_OFF;
                    fan_state = FAN_OFF;
                    curtain_open = CURTAIN_CLOSE;
                    light_apply_state();
                    fan_apply_state();
                    if(e3_curtain_addr.flag)
                    {
                        e3_curtain_set(e3_curtain_addr.periph, e3_curtain_addr.addr, curtain_open);
                    }
                    s1_missing_safe_applied = 1;
                }
            }
        }
    }
}

/*==========================================================================
 * 定时器 3 初始化（1ms 定时）
 *==========================================================================*/
static void timer3_init(void)
{
    timer_parameter_struct timer_init_struct;

    rcu_periph_clock_enable(RCU_TIMER3);

    timer_deinit(TIMER3);
    timer_init_struct.prescaler         = 4199;
    timer_init_struct.period            = 20;
    timer_init_struct.alignedmode       = TIMER_COUNTER_EDGE;
    timer_init_struct.counterdirection   = TIMER_COUNTER_UP;
    timer_init_struct.clockdivision     = TIMER_CKDIV_DIV1;
    timer_init_struct.repetitioncounter  = 0;
    timer_init(TIMER3, &timer_init_struct);

    nvic_irq_enable(TIMER3_IRQn, 1, 1);
    timer_interrupt_enable(TIMER3, TIMER_INT_UP);
    timer_enable(TIMER3);
}

/*==========================================================================
 * 定时器 3 中断服务函数（约 1ms 触发一次）
 *==========================================================================*/
void TIMER3_IRQHandler(void)
{
    if(timer_interrupt_flag_get(TIMER3, TIMER_INT_FLAG_UP) != RESET)
    {
        timer_interrupt_flag_clear(TIMER3, TIMER_INT_FLAG_UP);

        if(++time_count >= 50)
        {
            time_count = 0;
            second_flag = 1;
        }
    }
}