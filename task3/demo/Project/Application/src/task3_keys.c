#include "task3.h"
#include "s1.h"

static i2c_addr_def g_s1_key_addr;
static uint8_t g_pressed_key = SWN;
static uint32_t g_press_start_ms = 0U;
static uint8_t g_long_event_sent = 0U;

void task3_keys_init(void)
{
    g_pressed_key = SWN;
    g_press_start_ms = 0U;
    g_long_event_sent = 0U;
    g_s1_key_addr = s1_init(HT16K33_ADDRESS_S1);
}

uint8_t task3_keys_sample_button_mask(void)
{
    if(!g_s1_key_addr.flag)
    {
        return SWN;
    }

    return s1_key_scan(g_s1_key_addr.periph, g_s1_key_addr.addr);
}

task3_key_event_t task3_keys_update(uint8_t button_mask, uint32_t system_ms)
{
    task3_key_event_t event = TASK3_KEY_EVENT_NONE;

    if(button_mask != SWN && g_pressed_key == SWN)
    {
        g_pressed_key = button_mask;
        g_press_start_ms = system_ms;
        g_long_event_sent = 0U;
    }
    else if(button_mask == g_pressed_key && g_pressed_key != SWN)
    {
        if((g_pressed_key == SW1) &&
           (!g_long_event_sent) &&
           ((system_ms - g_press_start_ms) >= TASK3_KEY1_LONG_PRESS_MS))
        {
            event = TASK3_KEY_EVENT_LONG_PRESS_1;
            g_long_event_sent = 1U;
        }
    }
    else if(button_mask == SWN && g_pressed_key != SWN)
    {
        if((!g_long_event_sent) && ((system_ms - g_press_start_ms) >= TASK3_KEY_DEBOUNCE_MS))
        {
            if(g_pressed_key == SW1)
            {
                event = TASK3_KEY_EVENT_SHORT_PRESS_1;
            }
            else if(g_pressed_key == SW2)
            {
                event = TASK3_KEY_EVENT_SHORT_PRESS_2;
            }
            else if(g_pressed_key == SW3)
            {
                event = TASK3_KEY_EVENT_SHORT_PRESS_3;
            }
        }

        g_pressed_key = SWN;
        g_long_event_sent = 0U;
    }
    else if(button_mask != SWN && g_pressed_key != SWN && button_mask != g_pressed_key)
    {
        g_pressed_key = button_mask;
        g_press_start_ms = system_ms;
        g_long_event_sent = 0U;
    }

    return event;
}
