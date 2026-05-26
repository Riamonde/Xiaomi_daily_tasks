/*************************************************************************************************************
功能：     Task2 - 智能窗帘控制系统
           1. 读取光照值，手盖住窗帘全开，手移开窗帘全关
           2. 按键1：窗帘开 10%
           3. 按键2：窗帘关 10%
           4. 按键3：急停（电机关闭）
           5. 按键4：环境自适应模式开关
           6. 自适应模式下：手盖住→全开，手移开→中间，手电筒→全关
版本：     2026-5-12 V1.0
作者：     Assistant
文件格式：GB2312
*************************************************************************************************************/

#include "gd32f4xx.h"
#include "gd32f470z_eval.h"
#include "i2c.h"
#include "s1.h"
#include "s2.h"
#include "e3.h"
#include "task2.h"
#include "stdio.h"
#include "string.h"

/* 定时器相关变量 */
static volatile uint16_t time_count = 0;
static volatile uint8_t second_flag = 0;

/* 设备地址 */
static i2c_addr_def s1_key_addr;
static i2c_addr_def s2_light_addr;
static i2c_addr_def e3_curtain_addr;

/* 系统状态 */
static uint8_t curtain_position = CURTAIN_FULL_CLOSE;  /* 窗帘位置 0-100 */
#if TASK2_TEST_SCENARIO == TASK2_TEST_SCENARIO_KEYS_AUTO
static uint8_t current_mode = MODE_MANUAL;             /* 当前模式：手动/自动 */
static uint8_t last_key_value = SWN;
#endif
static uint8_t print_buffer[100];

/* 函数声明 */
static void curtain_set_position(uint8_t position);
static float read_light_value(void);
static void auto_mode_control(float light_value);

/*==========================================================================
 * 设置窗帘位置（0-100）
 *==========================================================================*/
static void curtain_set_position(uint8_t position)
{
    if(e3_curtain_addr.flag)
    {
        e3_set_position(e3_curtain_addr.periph, e3_curtain_addr.addr, position);
        curtain_position = position;
    }
}

/*==========================================================================
 * 读取光照值
 *==========================================================================*/
static float read_light_value(void)
{
    float light_value = 0;
    
    if(s2_light_addr.flag)
    {
        light_value = s2_read_bh1750_value(s2_light_addr.periph, s2_light_addr.addr);
    }
    
    return light_value;
}

/*==========================================================================
 * 环境自适应控制逻辑
 *==========================================================================*/
static void auto_mode_control(float light_value)
{
    if(light_value < LIGHT_THRESHOLD_DARK)
    {
        /* 手盖住传感器：窗帘全开 */
        if(curtain_position != CURTAIN_FULL_OPEN)
        {
            curtain_set_position(CURTAIN_FULL_OPEN);
            sprintf((char *)print_buffer, "AUTO: Dark (%.1f Lux) -> Full Open\r\n", light_value);
            debug_printf(EVAL_COM0, (char*)print_buffer);
        }
    }
    else if(light_value > LIGHT_THRESHOLD_BRIGHT)
    {
        /* 手电筒照射：窗帘全关 */
        if(curtain_position != CURTAIN_FULL_CLOSE)
        {
            curtain_set_position(CURTAIN_FULL_CLOSE);
            sprintf((char *)print_buffer, "AUTO: Bright (%.1f Lux) -> Full Close\r\n", light_value);
            debug_printf(EVAL_COM0, (char*)print_buffer);
        }
    }
    else
    {
        /* 正常光照：窗帘在中间位置 */
        if(curtain_position != CURTAIN_MIDDLE)
        {
            curtain_set_position(CURTAIN_MIDDLE);
            sprintf((char *)print_buffer, "AUTO: Normal (%.1f Lux) -> Middle\r\n", light_value);
            debug_printf(EVAL_COM0, (char*)print_buffer);
        }
    }
}

#if TASK2_TEST_SCENARIO == TASK2_TEST_SCENARIO_LIGHT_ONLY
/*==========================================================================
 * 测试项 1：仅验证光照联动
 * 手盖住 -> 全开，手移开 -> 全关
 *==========================================================================*/
static void light_only_control(float light_value)
{
    if(light_value < LIGHT_THRESHOLD_DARK)
    {
        if(curtain_position != CURTAIN_FULL_OPEN)
        {
            curtain_set_position(CURTAIN_FULL_OPEN);
            sprintf((char *)print_buffer, "LIGHT ONLY: Dark (%.1f Lux) -> Full Open\r\n", light_value);
            debug_printf(EVAL_COM0, (char*)print_buffer);
        }
    }
    else
    {
        if(curtain_position != CURTAIN_FULL_CLOSE)
        {
            curtain_set_position(CURTAIN_FULL_CLOSE);
            sprintf((char *)print_buffer, "LIGHT ONLY: Bright (%.1f Lux) -> Full Close\r\n", light_value);
            debug_printf(EVAL_COM0, (char*)print_buffer);
        }
    }
}

#else

/*==========================================================================
 * 测试项 2：按键 1/2/3/4 + 环境自适应模式
 *==========================================================================*/
static void handle_manual_key(uint8_t key_value)
{
    switch(key_value)
    {
        case KEY_CURTAIN_OPEN_10:
            if(curtain_position < CURTAIN_FULL_OPEN)
            {
                if(curtain_position > (CURTAIN_FULL_OPEN - 10))
                {
                    curtain_position = CURTAIN_FULL_OPEN;
                }
                else
                {
                    curtain_position += 10;
                }
                curtain_set_position(curtain_position);
                sprintf((char *)print_buffer, "KEY1: Open to %d%%\r\n", curtain_position);
                debug_printf(EVAL_COM0, (char*)print_buffer);
            }
            current_mode = MODE_MANUAL;
            break;

        case KEY_CURTAIN_CLOSE_10:
            if(curtain_position > CURTAIN_FULL_CLOSE)
            {
                if(curtain_position < 10)
                {
                    curtain_position = CURTAIN_FULL_CLOSE;
                }
                else
                {
                    curtain_position -= 10;
                }
                curtain_set_position(curtain_position);
                sprintf((char *)print_buffer, "KEY2: Close to %d%%\r\n", curtain_position);
                debug_printf(EVAL_COM0, (char*)print_buffer);
            }
            current_mode = MODE_MANUAL;
            break;

        case KEY_EMERGENCY_STOP:
            curtain_set_position(curtain_position);
            current_mode = MODE_MANUAL;
            sprintf((char *)print_buffer, "KEY3: EMERGENCY STOP!\r\n");
            debug_printf(EVAL_COM0, (char*)print_buffer);
            break;

        case KEY_AUTO_MODE:
            if(current_mode == MODE_AUTO)
            {
                current_mode = MODE_MANUAL;
                sprintf((char *)print_buffer, "KEY4: Switch to MANUAL MODE\r\n");
            }
            else
            {
                current_mode = MODE_AUTO;
                sprintf((char *)print_buffer, "KEY4: Switch to AUTO MODE\r\n");
            }
            debug_printf(EVAL_COM0, (char*)print_buffer);
            break;

        default:
            break;
    }
}

#endif

/*==========================================================================
 * 主函数
 *==========================================================================*/
int main(void)
{
    float light_value = 0;
    uint8_t key_value = SWN;
    
    /* 系统初始化 */
    nvic_priority_group_set(NVIC_PRIGROUP_PRE4_SUB0);
    gd_eval_com_init(EVAL_COM0);
    timer3_init();
    init_i2c();
    
    /* 初始化子板 */
    s1_key_addr = s1_init(HT16K33_ADDRESS_S1);
    s2_light_addr = s2_init(S2_BH1750_ADDRESS);
    e3_curtain_addr = e3_init(E3_CURTAIN_ADDRESS);

    /* E3 demo 里第一次动作前会留出启动时间 */
    delay_ms(5000);
    
    /* 初始状态：窗帘关闭，手动模式 */
    curtain_position = CURTAIN_FULL_CLOSE;
#if TASK2_TEST_SCENARIO == TASK2_TEST_SCENARIO_KEYS_AUTO
    current_mode = MODE_MANUAL;
#endif
    
    /* 打印初始化信息 */
    sprintf((char *)print_buffer, "\r\n=== Task2 Smart Curtain System ===\r\n");
    debug_printf(EVAL_COM0, (char*)print_buffer);
    
    if(s1_key_addr.flag)
        sprintf((char *)print_buffer, "S1 Key Panel: OK\r\n");
    else
        sprintf((char *)print_buffer, "S1 Key Panel: NOT FOUND\r\n");
    debug_printf(EVAL_COM0, (char*)print_buffer);
    
    if(s2_light_addr.flag)
        sprintf((char *)print_buffer, "S2 Light Sensor: OK\r\n");
    else
        sprintf((char *)print_buffer, "S2 Light Sensor: NOT FOUND\r\n");
    debug_printf(EVAL_COM0, (char*)print_buffer);
    
    if(e3_curtain_addr.flag)
        sprintf((char *)print_buffer, "E3 Curtain Motor: OK\r\n");
    else
        sprintf((char *)print_buffer, "E3 Curtain Motor: NOT FOUND\r\n");
    debug_printf(EVAL_COM0, (char*)print_buffer);
    
    sprintf((char *)print_buffer,
#if TASK2_TEST_SCENARIO == TASK2_TEST_SCENARIO_LIGHT_ONLY
            "Mode: LIGHT ONLY\r\n"
#else
            "Mode: KEY + AUTO MODE\r\n"
#endif
            );
    debug_printf(EVAL_COM0, (char*)print_buffer);
    
    /* 设置初始窗帘位置 */
    curtain_set_position(CURTAIN_FULL_CLOSE);
    
    /* 主循环 */
    while(1)
    {
        if(second_flag)
        {
            second_flag = 0;
            
            /* 读取光照值 */
            light_value = read_light_value();
            sprintf((char *)print_buffer, "Light: %.1f Lux | Position: %d%%\r\n",
                    light_value, curtain_position);
            debug_printf(EVAL_COM0, (char*)print_buffer);
            
#if TASK2_TEST_SCENARIO == TASK2_TEST_SCENARIO_LIGHT_ONLY
            /* 仅测试光照联动 */
            light_only_control(light_value);
#else
            /* 按键 + 自适应模式 */
            if(current_mode == MODE_AUTO)
            {
                auto_mode_control(light_value);
            }

            /* 按键检测：按 S1 demo 的节拍轮询 */
            if(s1_key_addr.flag)
            {
                key_value = s1_key_scan(s1_key_addr.periph, s1_key_addr.addr);

                if(key_value != SWN && last_key_value == SWN)
                {
                    handle_manual_key(key_value);
                }

                last_key_value = key_value;
            }
#endif
        }
    }
}

/*==========================================================================
 * 定时器 3 初始化（1ms 定时）
 *==========================================================================*/
void timer3_init(void)
{
    timer_parameter_struct timer_init_struct;
    
    rcu_periph_clock_enable(RCU_TIMER3);
    
    timer_deinit(TIMER3);
    timer_init_struct.prescaler         = 4199;
    timer_init_struct.period            = 20;
    timer_init_struct.alignedmode       = TIMER_COUNTER_EDGE;
    timer_init_struct.counterdirection  = TIMER_COUNTER_UP;
    timer_init_struct.clockdivision     = TIMER_CKDIV_DIV1;
    timer_init_struct.repetitioncounter = 0;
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
        
        if(++time_count >= 1000)
        {
            time_count = 0;
            second_flag = 1;
        }
    }
}

/*==========================================================================
 * 延时函数（毫秒级）
 *==========================================================================*/
void delay_ms(uint16_t mstime)
{
    uint16_t start_count = time_count;
    
    while(mstime > 0)
    {
        if(time_count != start_count)
        {
            start_count = time_count;
            mstime--;
        }
    }
}

/*==========================================================================
 * 串口打印函数
 *==========================================================================*/
uint16_t uart_print(uint32_t usart_periph, uint8_t *data, uint16_t len)
{
    uint8_t i;
    for(i = 0; i < len; i++)
    {
        while(usart_flag_get(usart_periph, USART_FLAG_TC) == RESET);
        usart_data_transmit(usart_periph, data[i]);
    }
    while(usart_flag_get(usart_periph, USART_FLAG_TC) == RESET);
    return len;
}

/*==========================================================================
 * 调试串口打印函数
 *==========================================================================*/
void debug_printf(uint32_t usart_periph, char *string)
{
    uint8_t buffer[200];
    uint16_t len;
    
    len = strlen(string);
    strncpy((char*)buffer, string, len);
    uart_print(usart_periph, buffer, len);
}