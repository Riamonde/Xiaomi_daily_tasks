#include "task3.h"
/*
 * task3 功能说明：
 * 1. E1 数码管实时显示温湿度，按键1短按可开关显示。
 * 2. 按键1长按进入/退出历史浏览模式，进入后 E1 RGB LED 点亮提示。
 * 3. 历史模式下，按键2/3 用于前进/后退浏览最近 100 条温湿度样本。
 * 4. 温湿度数据来自 S8 子板，显示与历史数据均保持最小闭环可验证。
 * 5. C3 联网与 HTTP 页面已后置，不参与当前最小闭环版本。
 */
#include "task3_sensor.h"
#include "task3_display.h"
#include "task3_history.h"
#include "task3_keys.h"
#include "task3_led.h"
#include "i2c.h"
#include "gd32f470z_eval.h"
#include <stdio.h>
#include <string.h>
#include <stdarg.h>

/* 调试输出缓冲区 */
static uint8_t g_debug_buffer[128];

/* 调试输出函数 - 类似 C2 demo 的实现 */
static void task3_debug_printf(uint32_t usart_periph, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    vsnprintf((char *)g_debug_buffer, sizeof(g_debug_buffer), format, args);
    va_end(args);
    
    uint16_t len = strlen((char *)g_debug_buffer);
    for(uint16_t i = 0; i < len; i++)
    {
        while(usart_flag_get(usart_periph, USART_FLAG_TC) == RESET);
        usart_data_transmit(usart_periph, g_debug_buffer[i]);
    }
}

static task3_app_state_t g_app_state = {
    false,  /* 初始关闭显示 */
    TASK3_VIEW_LIVE,
    0U,
    false
};

static task3_sample_t g_current_sample;
static volatile uint16_t g_tick_10ms = 0U;
static volatile uint16_t g_tick_1s = 0U;
static volatile uint32_t g_system_ms = 0U;
static void timer3_init(void);
static void task3_app_tick_10ms(void);
static void task3_app_tick_1s(void);

static void task3_app_init(void)
{
    gd_eval_com_init(EVAL_COM0);
    init_i2c();
    task3_sensor_init();
    task3_display_init();
    task3_history_init();
    task3_keys_init();
    task3_led_init();
    // task3_led_set_history_mode(false) 已在 task3_led_init() 中处理
    timer3_init();
}

static void task3_app_show_current_sample(void)
{
    task3_sample_t sample_to_show;

    if(g_app_state.view_mode == TASK3_VIEW_HISTORY)
    {
        if(task3_history_get_current(&sample_to_show))
        {
            task3_display_show_sample(&sample_to_show);
        }
        return;
    }

    task3_display_show_sample(&g_current_sample);
}

static void task3_app_refresh_view(void)
{
    if(!g_app_state.display_enabled)
    {
        return;
    }

    task3_app_show_current_sample();
}

static void task3_app_handle_event(task3_key_event_t event)
{
    switch(event)
    {
        case TASK3_KEY_EVENT_SHORT_PRESS_1:
            g_app_state.display_enabled = !g_app_state.display_enabled;
            task3_display_set_enabled(g_app_state.display_enabled);
            task3_app_refresh_view();
            task3_debug_printf(EVAL_COM0, "[EVENT] SW1 Short Press - Display %s\r\n", 
                   g_app_state.display_enabled ? "ON" : "OFF");
            break;
        case TASK3_KEY_EVENT_LONG_PRESS_1:
            if(g_app_state.view_mode == TASK3_VIEW_LIVE)
            {
                g_app_state.view_mode = TASK3_VIEW_HISTORY;
                task3_led_set_history_mode(true);
                task3_debug_printf(EVAL_COM0, "[EVENT] SW1 Long Press - Enter HISTORY mode, LED ON\r\n");
            }
            else
            {
                g_app_state.view_mode = TASK3_VIEW_LIVE;
                task3_led_set_history_mode(false);
                task3_debug_printf(EVAL_COM0, "[EVENT] SW1 Long Press - Exit HISTORY mode, LED OFF\r\n");
            }
            g_app_state.display_enabled = true;
            task3_display_set_enabled(true);
            task3_app_refresh_view();
            break;
        case TASK3_KEY_EVENT_SHORT_PRESS_2:
            if(g_app_state.view_mode == TASK3_VIEW_HISTORY)
            {
                (void)task3_history_move_prev();
                task3_app_refresh_view();
                task3_debug_printf(EVAL_COM0, "[EVENT] SW2 Short Press - History Prev (cursor=%d)\r\n", 
                       task3_history_cursor());
            }
            else
            {
                task3_debug_printf(EVAL_COM0, "[EVENT] SW2 Short Press - Ignored (not in history mode)\r\n");
            }
            break;
        case TASK3_KEY_EVENT_SHORT_PRESS_3:
            if(g_app_state.view_mode == TASK3_VIEW_HISTORY)
            {
                (void)task3_history_move_next();
                task3_app_refresh_view();
                task3_debug_printf(EVAL_COM0, "[EVENT] SW3 Short Press - History Next (cursor=%d)\r\n", 
                       task3_history_cursor());
            }
            else
            {
                task3_debug_printf(EVAL_COM0, "[EVENT] SW3 Short Press - Ignored (not in history mode)\r\n");
            }
            break;
        case TASK3_KEY_EVENT_NONE:
            // 无事件，不打印
            break;
        default:
            task3_debug_printf(EVAL_COM0, "[EVENT] Unknown event: %d\r\n", event);
            break;
    }
}

static void task3_app_tick_10ms(void)
{
    uint8_t button_mask;
    task3_key_event_t event;

    button_mask = task3_keys_sample_button_mask();
    event = task3_keys_update(button_mask, g_system_ms);
    task3_app_handle_event(event);
}

static void task3_app_tick_1s(void)
{
    if(!task3_sensor_read(&g_current_sample))
    {
        return;
    }

    (void)task3_history_push(&g_current_sample);

    if(g_app_state.view_mode == TASK3_VIEW_LIVE)
    {
        task3_app_show_current_sample();
    }
}

int main(void)
{
    task3_app_init();

    for(;;)
    {
        if(g_tick_10ms != 0U)
        {
            g_tick_10ms = 0U;
            task3_app_tick_10ms();
        }

        if(g_tick_1s != 0U)
        {
            g_tick_1s = 0U;
            task3_app_tick_1s();
        }
    }
}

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

void TIMER3_IRQHandler(void)
{
    static uint16_t tick_10ms_divider = 0U;

    if(timer_interrupt_flag_get(TIMER3, TIMER_INT_FLAG_UP) != RESET)
    {
        timer_interrupt_flag_clear(TIMER3, TIMER_INT_FLAG_UP);

        g_system_ms++;

        tick_10ms_divider++;
        if(tick_10ms_divider >= TASK3_KEY_SCAN_PERIOD_MS)
        {
            tick_10ms_divider = 0U;
            g_tick_10ms = 1U;
        }

        if(g_system_ms % TASK3_SAMPLE_PERIOD_MS == 0U)
        {
            g_tick_1s = 1U;
        }
    }
}
