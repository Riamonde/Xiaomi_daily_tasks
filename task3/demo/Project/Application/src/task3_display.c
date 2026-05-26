#include "task3_display.h"
#include "e1.h"
#include <stdio.h>

static bool g_display_enabled = true;
static bool g_display_ready = false;
static i2c_addr_def g_e1_display_addr;

static int task3_round_to_int(int16_t value_x10)
{
    if(value_x10 >= 0)
    {
        return (value_x10 + 5) / 10;
    }
    return (value_x10 - 5) / 10;
}

void task3_display_init(void)
{
    g_display_enabled = true;
    g_e1_display_addr = e1_init(HT16K33_ADDRESS_E1);
    g_display_ready = (g_e1_display_addr.flag != 0U);
}

void task3_display_set_enabled(bool enabled)
{
    g_display_enabled = enabled;

    if(!g_display_ready)
    {
        return;
    }

    if(enabled)
    {
        i2c_cmd_write(g_e1_display_addr.periph, g_e1_display_addr.addr, DISPLAY_ON);
    }
    else
    {
        i2c_byte_write(g_e1_display_addr.periph, g_e1_display_addr.addr, 0x02, 0x00);
        i2c_byte_write(g_e1_display_addr.periph, g_e1_display_addr.addr, 0x03, 0x00);
        i2c_byte_write(g_e1_display_addr.periph, g_e1_display_addr.addr, 0x04, 0x00);
        i2c_byte_write(g_e1_display_addr.periph, g_e1_display_addr.addr, 0x05, 0x00);
        i2c_byte_write(g_e1_display_addr.periph, g_e1_display_addr.addr, 0x06, 0x00);
        i2c_byte_write(g_e1_display_addr.periph, g_e1_display_addr.addr, 0x07, 0x00);
        i2c_byte_write(g_e1_display_addr.periph, g_e1_display_addr.addr, 0x08, 0x00);
        i2c_byte_write(g_e1_display_addr.periph, g_e1_display_addr.addr, 0x09, 0x00);
        i2c_cmd_write(g_e1_display_addr.periph, g_e1_display_addr.addr, DISPLAY_OFF);
    }
}

bool task3_display_is_enabled(void)
{
    return g_display_enabled;
}

void task3_display_format_digits(const task3_sample_t *sample, char digits_out[5])
{
    int temperature;
    int humidity;

    if((sample == 0) || (digits_out == 0))
    {
        return;
    }

    temperature = task3_round_to_int(sample->temperature_x10);
    humidity = task3_round_to_int((int16_t)sample->humidity_x10);

    if(temperature < 0)
    {
        temperature = 0;
    }
    if(temperature > 99)
    {
        temperature = 99;
    }
    if(humidity < 0)
    {
        humidity = 0;
    }
    if(humidity > 99)
    {
        humidity = 99;
    }

    (void)snprintf(digits_out, 5U, "%02d%02d", temperature, humidity);
}

void task3_display_show_sample(const task3_sample_t *sample)
{
    char digits[TASK3_DISPLAY_DIGITS + 1];
    int d0;
    int d1;
    int d2;
    int d3;

    if((sample == 0) || (!g_display_enabled) || (!g_display_ready))
    {
        return;
    }

    task3_display_format_digits(sample, digits);

    d0 = digits[0] - '0';
    d1 = digits[1] - '0';
    d2 = digits[2] - '0';
    d3 = digits[3] - '0';

    e1_digital_display(g_e1_display_addr.periph,
                       g_e1_display_addr.addr,
                       (uint8_t)d0,
                       (uint8_t)d1,
                       (uint8_t)d2,
                       (uint8_t)d3);
}
