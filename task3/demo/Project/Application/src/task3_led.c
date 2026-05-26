#include "task3_led.h"
#include "e1.h"
#include "gd32f470z_eval.h"
#include <stdio.h>
#include <stdarg.h>
#include <string.h>

static i2c_addr_def g_led_addr;

/* LED调试输出函数 */
static void led_debug_printf(const char *format, ...)
{
    static uint8_t buffer[128];
    va_list args;
    va_start(args, format);
    vsnprintf((char *)buffer, sizeof(buffer), format, args);
    va_end(args);
    
    uint16_t len = strlen((char *)buffer);
    for(uint16_t i = 0; i < len; i++)
    {
        while(usart_flag_get(EVAL_COM0, USART_FLAG_TC) == RESET);
        usart_data_transmit(EVAL_COM0, buffer[i]);
    }
}

static void task3_led_all_off(void)
{
    if(!g_led_addr.flag) return;
    i2c_byte_write(g_led_addr.periph, g_led_addr.addr, ALLLED_ON_L, 0x00);
    i2c_byte_write(g_led_addr.periph, g_led_addr.addr, ALLLED_ON_H, 0x00);
    i2c_byte_write(g_led_addr.periph, g_led_addr.addr, ALLLED_OFF_L, 0x00);
    i2c_byte_write(g_led_addr.periph, g_led_addr.addr, ALLLED_OFF_H, 0x10);
}

void task3_led_init(void)
{
    // 调试：打印初始化信息
    led_debug_printf("[LED] Initializing PCA9685...\r\n");
    
    g_led_addr = e1_init(PCA9685_ADDRESS_E1);
    
    if(g_led_addr.flag)
    {
        led_debug_printf("[LED] PCA9685 found on I2C%d, addr=0x%02X\r\n", 
               g_led_addr.periph == I2C0 ? 0 : 1, g_led_addr.addr);
        
        // 初始化PCA9685
        i2c_byte_write(g_led_addr.periph, g_led_addr.addr, E1_PCA9685_MODE1, 0x00);
        task3_led_all_off();
        
        led_debug_printf("[LED] PCA9685 initialized and LEDs off\r\n");
    }
    else
    {
        led_debug_printf("[LED] ERROR: PCA9685 NOT FOUND!\r\n");
        led_debug_printf("[LED] Check I2C connections and device address\r\n");
    }
}

void task3_led_set_history_mode(bool enabled)
{
    if(!g_led_addr.flag)
    {
        return;
    }

    if(enabled)
    {
        e1_rgb_control(g_led_addr.periph, g_led_addr.addr, 60, 60, 60);
    }
    else
    {
        task3_led_all_off();
    }
}
