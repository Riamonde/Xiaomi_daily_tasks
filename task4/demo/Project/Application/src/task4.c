/*************************************************************************************************************
 * task4: smart fan
 * Hardware: U1P + S1 + E1 + E2 + S6 + S7 + S8(SHT3x)
 *************************************************************************************************************/

#include "gd32f4xx.h"
#include "gd32f470z_eval.h"
#include "task4.h"
#include "i2c.h"
#include "e1.h"
#include "e2.h"
#include "s1.h"
#include "s2_th.h"
#include "s6.h"
#include "s7.h"
#include <stdio.h>
#include <string.h>

#define LONG_PRESS_MS             1200u
#define DEBOUNCE_MS               30u
#define KEY_SCAN_INTERVAL_MS      20u
#define SENSOR_INTERVAL_MS         300u
#define DISPLAY_TIMEOUT_MS        3000u

#define LED_MANUAL_R              60u
#define LED_MANUAL_G              60u
#define LED_MANUAL_B              60u
#define LED_CONTINUOUS_R           0u
#define LED_CONTINUOUS_G          60u
#define LED_CONTINUOUS_B          60u
#define LED_DISTANCE_R             0u
#define LED_DISTANCE_G             0u
#define LED_DISTANCE_B            80u
#define LED_TEMP_INPUT_R          80u
#define LED_TEMP_INPUT_G          40u
#define LED_TEMP_INPUT_B           0u
#define LED_TEMP_CONTROL_R         0u
#define LED_TEMP_CONTROL_G         80u
#define LED_TEMP_CONTROL_B         0u

typedef enum
{
    TEMP_MODE_OFF = 0,
    TEMP_MODE_INPUT,
    TEMP_MODE_CONTROL
} temp_mode_t;

static volatile uint16_t delay_count = 0;
static volatile uint16_t key_scan_count = 0;
static volatile uint16_t sensor_count = 0;
static volatile uint8_t key_scan_flag = 0;
static volatile uint8_t sensor_flag = 0;
static volatile uint32_t system_ms = 0;

static i2c_addr_def s1_key_addr;
static i2c_addr_def e1_tube_addr;
static i2c_addr_def e1_rgb_addr;
static i2c_addr_def e2_fan_addr;
static i2c_addr_def s6_addr;
static i2c_addr_def s7_addr;
static i2c_addr_def s8_th_addr;

static uint8_t print_buffer[140];
static uint8_t s6_data[2];

static uint8_t fan_on = 0;
static uint8_t fan_speed = 0;
static uint8_t continuous_display = 0;
static uint8_t distance_mode = 0;
static temp_mode_t temp_mode = TEMP_MODE_OFF;
static uint8_t target_temp = 0;
static uint8_t target_digits = 0;
static uint32_t display_until_ms = 0;

static uint8_t pressed_key = SWN;
static uint32_t press_start_ms = 0;
static uint8_t long_event_sent = 0;

static uint8_t clamp_speed(int value);
static void display_digits(uint8_t d1, uint8_t d2, uint8_t d3, uint8_t d4);
static void display_blank(void);
static void display_speed(void);
static void display_target_temp(void);
static void update_display(void);
static void led_set_rgb(uint8_t r, uint8_t g, uint8_t b);
static void update_mode_led(void);
static void set_speed(uint8_t speed);
static void fan_power_set(uint8_t on);
static uint8_t read_distance_speed(uint8_t *speed);
static uint8_t read_temperature(float *temperature);
static uint8_t read_presence(void);
static void enter_temp_input_mode(void);
static void exit_temp_mode(void);
static void handle_temp_control(void);
static void handle_sensor_update(void);
static void process_short_key(uint8_t key);
static void process_long_key(uint8_t key);
static void process_key_scan(void);
static void print_addr_result(const char *name, i2c_addr_def addr);

int main(void)
{
    nvic_priority_group_set(NVIC_PRIGROUP_PRE4_SUB0);
    gd_eval_com_init(EVAL_COM0);
    timer3_init();
    init_i2c();

    s1_key_addr = s1_init(HT16K33_ADDRESS_S1);
    e1_rgb_addr = e1_init(PCA9685_ADDRESS_E1);
    e1_tube_addr = e1_init(HT16K33_ADDRESS_E1);
    e2_fan_addr = e2_init(PCA9685_ADDRESS_E2);
    s6_addr = s6_init(GD32F330_ADDRESS_S6);
    s7_addr = s7_init(PCA9557_ADDRESS_S7);
    s8_th_addr = s2_th_init(TH_ADDRESS_S2);

    debug_printf(EVAL_COM0, "\r\ntask4 smart fan start\r\n");
    print_addr_result("S1 key", s1_key_addr);
    print_addr_result("E1 led", e1_rgb_addr);
    print_addr_result("E1 tube", e1_tube_addr);
    print_addr_result("E2 fan", e2_fan_addr);
    print_addr_result("S6 ultrasonic", s6_addr);
    print_addr_result("S7 PIR", s7_addr);
    print_addr_result("S8 SHT3x", s8_th_addr);

    display_digits(8, 8, 8, 8);
    led_set_rgb(LED_MANUAL_R, LED_MANUAL_G, LED_MANUAL_B);
    delay_ms(400);
    led_set_rgb(0, 0, 0);
    display_blank();

    while(1)
    {
        if(key_scan_flag)
        {
            key_scan_flag = 0;
            process_key_scan();
        }

        if(sensor_flag)
        {
            sensor_flag = 0;
            handle_sensor_update();
        }

        update_display();
    }
}

static uint8_t clamp_speed(int value)
{
    if(value < 0)
    {
        return 0;
    }
    if(value > 100)
    {
        return 100;
    }
    return (uint8_t)value;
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

static void display_speed(void)
{
    display_digits(NODIS, fan_speed / 100, (fan_speed / 10) % 10, fan_speed % 10);
}

static void display_target_temp(void)
{
    if(target_digits == 0)
    {
        display_digits(NODIS, NODIS, NODIS, NODIS);
    }
    else if(target_digits == 1)
    {
        display_digits(NODIS, NODIS, NODIS, target_temp);
    }
    else
    {
        display_digits(NODIS, NODIS, target_temp / 10, target_temp % 10);
    }
}

static void update_display(void)
{
    if(temp_mode == TEMP_MODE_INPUT)
    {
        display_target_temp();
    }
    else if(continuous_display || (display_until_ms > system_ms))
    {
        display_speed();
    }
    else
    {
        display_blank();
    }
}

static void led_set_rgb(uint8_t r, uint8_t g, uint8_t b)
{
    if(e1_rgb_addr.flag)
    {
        e1_rgb_control(e1_rgb_addr.periph, e1_rgb_addr.addr, r, g, b);
    }
}

static void update_mode_led(void)
{
    if(!fan_on)
    {
        led_set_rgb(0, 0, 0);
    }
    else if(temp_mode == TEMP_MODE_INPUT)
    {
        led_set_rgb(LED_TEMP_INPUT_R, LED_TEMP_INPUT_G, LED_TEMP_INPUT_B);
    }
    else if(temp_mode == TEMP_MODE_CONTROL)
    {
        led_set_rgb(LED_TEMP_CONTROL_R, LED_TEMP_CONTROL_G, LED_TEMP_CONTROL_B);
    }
    else if(distance_mode)
    {
        led_set_rgb(LED_DISTANCE_R, LED_DISTANCE_G, LED_DISTANCE_B);
    }
    else if(continuous_display)
    {
        led_set_rgb(LED_CONTINUOUS_R, LED_CONTINUOUS_G, LED_CONTINUOUS_B);
    }
    else
    {
        led_set_rgb(LED_MANUAL_R, LED_MANUAL_G, LED_MANUAL_B);
    }
}

static void set_speed(uint8_t speed)
{
    fan_speed = clamp_speed(speed);
    if(e2_fan_addr.flag)
    {
        e2_speed_control(e2_fan_addr.periph, e2_fan_addr.addr, fan_speed);
    }
}

static void fan_power_set(uint8_t on)
{
    fan_on = on;
    if(fan_on)
    {
        if(temp_mode == TEMP_MODE_OFF && !distance_mode && fan_speed == 0)
        {
            set_speed(50);
        }
    }
    else
    {
        set_speed(0);
    }
    update_mode_led();
}

static uint8_t read_distance_speed(uint8_t *speed)
{
    uint16_t distance;

    if(!s6_addr.flag)
    {
        s6_addr = s6_init(GD32F330_ADDRESS_S6);
    }
    if(!s6_addr.flag || !s6_read_distance(s6_addr.periph, s6_addr.addr, s6_data))
    {
        return 0;
    }

    distance = ((uint16_t)s6_data[0] << 8) + s6_data[1];
    if(distance <= 40)
    {
        *speed = 10;
    }
    else if(distance <= 80)
    {
        *speed = 30;
    }
    else
    {
        *speed = 50;
    }
    return 1;
}

static uint8_t read_temperature(float *temperature)
{
    s2_th_para value;

    if(!s8_th_addr.flag)
    {
        s8_th_addr = s2_th_init(TH_ADDRESS_S2);
    }
    if(!s8_th_addr.flag)
    {
        return 0;
    }

    value = s2_th_read_sht3x(s8_th_addr.periph, s8_th_addr.addr);
    *temperature = value.temperature;
    return 1;
}

static uint8_t read_presence(void)
{
    if(!s7_addr.flag)
    {
        s7_addr = s7_init(PCA9557_ADDRESS_S7);
    }
    if(!s7_addr.flag)
    {
        return 0;
    }
    return s7_get_status(s7_addr.periph, s7_addr.addr);
}

static void enter_temp_input_mode(void)
{
    temp_mode = TEMP_MODE_INPUT;
    distance_mode = 0;
    fan_power_set(1);
    set_speed(0);
    target_temp = 0;
    target_digits = 0;
    continuous_display = 0;
    update_mode_led();
}

static void exit_temp_mode(void)
{
    temp_mode = TEMP_MODE_OFF;
    target_temp = 0;
    target_digits = 0;
    set_speed(50);
    update_mode_led();
}

static void handle_temp_control(void)
{
    float current_temp;
    int diff;

    if(!fan_on)
    {
        return;
    }
    if(!read_temperature(&current_temp))
    {
        set_speed(0);
        return;
    }
    if(!read_presence())
    {
        set_speed(0);
        return;
    }
    if(current_temp <= (float)target_temp)
    {
        set_speed(0);
        return;
    }

    diff = (int)(current_temp - (float)target_temp + 0.5f);
    if(diff < 1)
    {
        diff = 1;
    }
    set_speed(clamp_speed(diff * 10));
}

static void handle_sensor_update(void)
{
    uint8_t speed;

    if(!fan_on)
    {
        return;
    }

    if(temp_mode == TEMP_MODE_CONTROL)
    {
        handle_temp_control();
    }
    else if(distance_mode)
    {
        if(read_distance_speed(&speed))
        {
            set_speed(speed);
        }
    }
}

static void process_short_key(uint8_t key)
{
    if(temp_mode == TEMP_MODE_INPUT)
    {
        if(key >= SW1 && key <= SW6 && target_digits < 2)
        {
            target_temp = (uint8_t)(target_temp * 10 + key);
            target_digits++;
        }
        else if(key == SW7 && target_digits == 2)
        {
            temp_mode = TEMP_MODE_CONTROL;
            handle_temp_control();
            update_mode_led();
        }
        return;
    }

    if(temp_mode == TEMP_MODE_CONTROL && key == SW7)
    {
        set_speed(0);
        enter_temp_input_mode();
        return;
    }

    switch(key)
    {
        case SW1:
            fan_power_set(!fan_on);
            if(fan_on && temp_mode == TEMP_MODE_OFF && !distance_mode)
            {
                set_speed(50);
            }
            break;
        case SW2:
            if(fan_on && temp_mode == TEMP_MODE_OFF && !distance_mode)
            {
                set_speed(clamp_speed(fan_speed + 10));
            }
            break;
        case SW3:
            if(fan_on && temp_mode == TEMP_MODE_OFF && !distance_mode)
            {
                set_speed(clamp_speed(fan_speed - 10));
            }
            break;
        case SW4:
            display_until_ms = system_ms + DISPLAY_TIMEOUT_MS;
            break;
        case SW5:
            if(temp_mode == TEMP_MODE_OFF)
            {
                distance_mode = !distance_mode;
                if(distance_mode)
                {
                    fan_power_set(1);
                    handle_sensor_update();
                }
                update_mode_led();
            }
            break;
        case SW6:
            if(temp_mode == TEMP_MODE_OFF)
            {
                enter_temp_input_mode();
            }
            else
            {
                exit_temp_mode();
            }
            break;
        default:
            break;
    }
}

static void process_long_key(uint8_t key)
{
    if(key == SW4 && temp_mode != TEMP_MODE_INPUT)
    {
        continuous_display = !continuous_display;
        if(!continuous_display)
        {
            display_until_ms = 0;
        }
        update_mode_led();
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
    uint16_t i;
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
    uint8_t buffer[140];
    uint16_t len = (uint16_t)strlen(string);
    if(len >= sizeof(buffer))
    {
        len = sizeof(buffer) - 1;
    }
    memcpy(buffer, string, len);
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
        if(key_scan_count++ >= KEY_SCAN_INTERVAL_MS)
        {
            key_scan_count = 0;
            key_scan_flag = 1;
        }
        if(sensor_count++ >= SENSOR_INTERVAL_MS)
        {
            sensor_count = 0;
            sensor_flag = 1;
        }
    }
}
