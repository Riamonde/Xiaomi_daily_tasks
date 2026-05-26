/*************************************************************************************************************
功能：task3 智能温湿度计 V2 调试增强版
硬件：U1P + S1按键板 + SHT3x温湿度传感器板 + E1数码管/LED板
说明：
  1. 短按 SW1：打开/关闭温湿度计。
  2. 正常显示模式：E1 四位数码管每秒更新一次温湿度。
     例如温度 27.3、湿度 42.7，四舍五入后显示 2743。
  3. 长按 SW1：进入/退出历史记录模式；进入时 E1 LED 点亮，退出时 LED 熄灭。
  4. 历史记录模式：队列保存最近 100 个温湿度值；SW2 查看更新的一条，SW3 查看更早的一条。
  5. 调试提示：
     - 上电后数码管短暂显示 8888，说明 E1 数码管初始化成功。
     - 打开温湿度计后如果显示 7777，说明没有找到温湿度传感器。
*************************************************************************************************************/

#include "gd32f4xx.h"
#include "gd32f470z_eval.h"
#include "task3.h"
#include "i2c.h"
#include "e1.h"
#include "s1.h"
#include "s2_th.h"
#include <stdio.h>
#include <string.h>

#define HISTORY_SIZE            100u
#define LONG_PRESS_MS           1200u
#define DEBOUNCE_MS             30u
#define KEY_SCAN_INTERVAL_MS    20u

#define LED_ON_R                60u
#define LED_ON_G                60u
#define LED_ON_B                60u

/* 定时器相关变量 */
static volatile uint16_t delay_count = 0;
static volatile uint16_t second_count = 0;
static volatile uint16_t key_scan_count = 0;
static volatile uint8_t second_flag = 0;
static volatile uint8_t key_scan_flag = 0;
static volatile uint32_t system_ms = 0;

/* I2C 子板地址 */
static i2c_addr_def s1_key_addr;
static i2c_addr_def s2_th_addr;
static i2c_addr_def e1_tube_addr;
static i2c_addr_def e1_rgb_addr;

/* 串口打印缓冲 */
static uint8_t print_buffer[120];

/* 温湿度记录 */
typedef struct
{
    uint8_t temperature_i;
    uint8_t humidity_i;
    float temperature_f;
    float humidity_f;
} th_record_t;

static th_record_t history[HISTORY_SIZE];
static uint8_t history_head = 0;
static uint8_t history_count = 0;
static uint8_t history_offset = 0;
static th_record_t latest_record;

/* 工作状态 */
static uint8_t meter_on = 0;
static uint8_t history_mode = 0;

/* 按键状态机 */
static uint8_t pressed_key = SWN;
static uint32_t press_start_ms = 0;
static uint8_t long_event_sent = 0;

static uint8_t round_to_0_99(float value);
static void display_digits(uint8_t d1, uint8_t d2, uint8_t d3, uint8_t d4);
static void display_blank(void);
static void display_record(const th_record_t *record);
static void led_set(uint8_t on);
static void history_push(const th_record_t *record);
static uint8_t history_get_by_offset(uint8_t offset, th_record_t *record);
static uint8_t read_sensor_and_update_display(void);
static void enter_history_mode(void);
static void exit_history_mode(void);
static void process_short_key(uint8_t key);
static void process_long_key(uint8_t key);
static void process_key_scan(void);
static void print_addr_result(const char *name, i2c_addr_def addr);
static void i2c_scan_and_print(void);

int main(void)
{
    nvic_priority_group_set(NVIC_PRIGROUP_PRE4_SUB0);
    gd_eval_com_init(EVAL_COM0);

    timer3_init();
    init_i2c();

    debug_printf(EVAL_COM0, "\r\ntask3 v2 start\r\n");
    i2c_scan_and_print();

    s1_key_addr = s1_init(HT16K33_ADDRESS_S1);
    s2_th_addr = s2_th_init(TH_ADDRESS_S2);
    e1_rgb_addr = e1_init(PCA9685_ADDRESS_E1);
    e1_tube_addr = e1_init(HT16K33_ADDRESS_E1);

    print_addr_result("S1 key", s1_key_addr);
    print_addr_result("SHT3x", s2_th_addr);
    print_addr_result("E1 led", e1_rgb_addr);
    print_addr_result("E1 tube", e1_tube_addr);

    latest_record.temperature_i = 0;
    latest_record.humidity_i = 0;
    latest_record.temperature_f = 0.0f;
    latest_record.humidity_f = 0.0f;

    /* 上电自检：如果 E1 数码管正常，会先显示 8888 再熄灭 */
    display_digits(8, 8, 8, 8);
    led_set(1);
    delay_ms(500);
    led_set(0);
    delay_ms(300);
    display_blank();

    while(1)
    {
        if(key_scan_flag)
        {
            key_scan_flag = 0;
            process_key_scan();
        }

        if(second_flag)
        {
            second_flag = 0;

            if(meter_on && !history_mode)
            {
                read_sensor_and_update_display();
            }
        }
    }
}

static uint8_t round_to_0_99(float value)
{
    int v;

    if(value >= 0.0f)
    {
        v = (int)(value + 0.5f);
    }
    else
    {
        v = (int)(value - 0.5f);
    }

    if(v < 0)
    {
        v = 0;
    }
    if(v > 99)
    {
        v = 99;
    }

    return (uint8_t)v;
}

static void display_digits(uint8_t d1, uint8_t d2, uint8_t d3, uint8_t d4)
{
    if(e1_tube_addr.flag)
    {
        e1_digital_display(e1_tube_addr.periph, e1_tube_addr.addr, d1, d2, d3, d4);
    }
}

static void display_blank(void)
{
    display_digits(NODIS, NODIS, NODIS, NODIS);
}

static void display_record(const th_record_t *record)
{
    uint8_t t = record->temperature_i;
    uint8_t h = record->humidity_i;

    display_digits(t / 10, t % 10, h / 10, h % 10);
}

static void led_set(uint8_t on)
{
    if(e1_rgb_addr.flag)
    {
        if(on)
        {
            e1_rgb_control(e1_rgb_addr.periph, e1_rgb_addr.addr, LED_ON_R, LED_ON_G, LED_ON_B);
        }
        else
        {
            e1_rgb_control(e1_rgb_addr.periph, e1_rgb_addr.addr, 0, 0, 0);
        }
    }
}

static void history_push(const th_record_t *record)
{
    history[history_head] = *record;
    history_head = (uint8_t)((history_head + 1) % HISTORY_SIZE);

    if(history_count < HISTORY_SIZE)
    {
        history_count++;
    }
}

static uint8_t history_get_by_offset(uint8_t offset, th_record_t *record)
{
    uint8_t index;

    if(history_count == 0 || offset >= history_count)
    {
        return 0;
    }

    index = (uint8_t)((history_head + HISTORY_SIZE - 1 - offset) % HISTORY_SIZE);
    *record = history[index];
    return 1;
}

static uint8_t read_sensor_and_update_display(void)
{
    s2_th_para value;

    /* 如果上电时没找到，后续每次打开/刷新时再尝试一次，避免先插后上电或接触不良导致一直找不到 */
    if(!s2_th_addr.flag)
    {
        s2_th_addr = s2_th_init(TH_ADDRESS_S2);
    }

    if(!s2_th_addr.flag)
    {
        display_digits(7, 7, 7, 7);
        debug_printf(EVAL_COM0, "SHT3x not found, display 7777\r\n");
        return 0;
    }

    value = s2_th_read_sht3x(s2_th_addr.periph, s2_th_addr.addr);

    latest_record.temperature_f = value.temperature;
    latest_record.humidity_f = value.humidity;
    latest_record.temperature_i = round_to_0_99(value.temperature);
    latest_record.humidity_i = round_to_0_99(value.humidity);

    history_push(&latest_record);
    display_record(&latest_record);

    /* 为了避免 printf 浮点支持问题，串口只打印四舍五入后的整数 */
    snprintf((char *)print_buffer, sizeof(print_buffer),
             "T=%02d H=%02d display=%02d%02d\r\n",
             latest_record.temperature_i, latest_record.humidity_i,
             latest_record.temperature_i, latest_record.humidity_i);
    debug_printf(EVAL_COM0, (char *)print_buffer);

    return 1;
}

static void enter_history_mode(void)
{
    th_record_t record;

    meter_on = 1;
    history_mode = 1;
    history_offset = 0;
    led_set(1);

    if(history_count == 0)
    {
        read_sensor_and_update_display();
    }

    if(history_get_by_offset(history_offset, &record))
    {
        display_record(&record);
    }
    else
    {
        display_digits(7, 7, 7, 7);
    }

    debug_printf(EVAL_COM0, "enter history mode\r\n");
}

static void exit_history_mode(void)
{
    history_mode = 0;
    led_set(0);

    if(meter_on && history_count > 0)
    {
        display_record(&latest_record);
    }
    else if(meter_on)
    {
        read_sensor_and_update_display();
    }
    else
    {
        display_blank();
    }

    debug_printf(EVAL_COM0, "exit history mode\r\n");
}

static void process_short_key(uint8_t key)
{
    th_record_t record;

    if(key == SW1)
    {
        if(history_mode)
        {
            return;
        }

        meter_on = !meter_on;
        if(meter_on)
        {
            /* 先显示 1111，证明短按已经被识别，然后马上读取温湿度 */
            display_digits(1, 1, 1, 1);
            debug_printf(EVAL_COM0, "meter on\r\n");
            read_sensor_and_update_display();
        }
        else
        {
            display_blank();
            led_set(0);
            debug_printf(EVAL_COM0, "meter off\r\n");
        }
    }
    else if(history_mode && key == SW2)
    {
        if(history_offset > 0)
        {
            history_offset--;
        }
        if(history_get_by_offset(history_offset, &record))
        {
            display_record(&record);
        }
    }
    else if(history_mode && key == SW3)
    {
        if(history_offset + 1 < history_count)
        {
            history_offset++;
        }
        if(history_get_by_offset(history_offset, &record))
        {
            display_record(&record);
        }
    }
}

static void process_long_key(uint8_t key)
{
    if(key == SW1)
    {
        if(history_mode)
        {
            exit_history_mode();
        }
        else
        {
            enter_history_mode();
        }
    }
}

static void process_key_scan(void)
{
    uint8_t key = SWN;
    uint32_t now = system_ms;

    if(s1_key_addr.flag)
    {
        key = s1_key_scan(s1_key_addr.periph, s1_key_addr.addr);
    }

    if(key != SWN && pressed_key == SWN)
    {
        pressed_key = key;
        press_start_ms = now;
        long_event_sent = 0;
    }
    else if(key == pressed_key && pressed_key != SWN)
    {
        if(!long_event_sent && (now - press_start_ms >= LONG_PRESS_MS))
        {
            process_long_key(pressed_key);
            long_event_sent = 1;
        }
    }
    else if(key == SWN && pressed_key != SWN)
    {
        if(!long_event_sent && (now - press_start_ms >= DEBOUNCE_MS))
        {
            process_short_key(pressed_key);
        }
        pressed_key = SWN;
        long_event_sent = 0;
    }
    else if(key != SWN && pressed_key != SWN && key != pressed_key)
    {
        pressed_key = key;
        press_start_ms = now;
        long_event_sent = 0;
    }
}

static void print_addr_result(const char *name, i2c_addr_def addr)
{
    if(addr.flag)
    {
        snprintf((char *)print_buffer, sizeof(print_buffer), "%s found: addr=0x%02X\r\n", name, addr.addr);
    }
    else
    {
        snprintf((char *)print_buffer, sizeof(print_buffer), "%s not found\r\n", name);
    }
    debug_printf(EVAL_COM0, (char *)print_buffer);
}

static void i2c_scan_and_print(void)
{
    uint16_t addr;

    debug_printf(EVAL_COM0, "I2C0 scan:");
    for(addr = 0x20; addr <= 0xF0; addr += 2)
    {
        if(i2c_addr_poll(I2C0, (uint8_t)addr))
        {
            snprintf((char *)print_buffer, sizeof(print_buffer), " 0x%02X", (unsigned int)addr);
            debug_printf(EVAL_COM0, (char *)print_buffer);
        }
    }
    debug_printf(EVAL_COM0, "\r\nI2C1 scan:");
    for(addr = 0x20; addr <= 0xF0; addr += 2)
    {
        if(i2c_addr_poll(I2C1, (uint8_t)addr))
        {
            snprintf((char *)print_buffer, sizeof(print_buffer), " 0x%02X", (unsigned int)addr);
            debug_printf(EVAL_COM0, (char *)print_buffer);
        }
    }
    debug_printf(EVAL_COM0, "\r\n");
}

/***********************************************************************************************************
// timer3 init 1ms 定时
************************************************************************************************************/
void timer3_init(void)
{
    timer_parameter_struct timer_init_struct;

    rcu_periph_clock_enable(RCU_TIMER3);

    timer_deinit(TIMER3);
    timer_init_struct.prescaler = 4199;
    timer_init_struct.period = 20;
    timer_init_struct.alignedmode = TIMER_COUNTER_EDGE;
    timer_init_struct.counterdirection = TIMER_COUNTER_UP;
    timer_init_struct.clockdivision = TIMER_CKDIV_DIV1;
    timer_init_struct.repetitioncounter = 0;
    timer_init(TIMER3, &timer_init_struct);

    nvic_irq_enable(TIMER3_IRQn, 1, 1);
    timer_interrupt_enable(TIMER3, TIMER_INT_UP);
    timer_enable(TIMER3);
}

void delay_ms(uint16_t mstime)
{
    delay_count = mstime;
    while(delay_count)
    {
    }
}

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

void debug_printf(uint32_t usart_periph, char *string)
{
    uint8_t buffer[120];
    uint16_t len;

    len = strlen(string);
    if(len >= sizeof(buffer))
    {
        len = sizeof(buffer) - 1;
    }
    strncpy((char *)buffer, string, len);
    uart_print(usart_periph, buffer, len);
}

void TIMER3_IRQHandler(void)
{
    if(timer_interrupt_flag_get(TIMER3, TIMER_INT_FLAG_UP))
    {
        timer_interrupt_flag_clear(TIMER3, TIMER_INT_FLAG_UP);

        system_ms++;

        if(delay_count > 0)
        {
            delay_count--;
        }

        if(second_count++ >= 1000)
        {
            second_count = 0;
            second_flag = 1;
        }

        if(key_scan_count++ >= KEY_SCAN_INTERVAL_MS)
        {
            key_scan_count = 0;
            key_scan_flag = 1;
        }
    }
}
