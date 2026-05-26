#ifndef TASK3_H
#define TASK3_H

#include "gd32f4xx.h"
#include <stdbool.h>
#include <stdint.h>

#define TASK3_SAMPLE_PERIOD_MS  1000U
#define TASK3_KEY_SCAN_PERIOD_MS 10U
#define TASK3_HISTORY_CAPACITY   100U
#define TASK3_DISPLAY_DIGITS     4U

#define TASK3_TEMPERATURE_SCALE  10
#define TASK3_HUMIDITY_SCALE     10

#define TASK3_DEFAULT_TEMPERATURE_X10  273
#define TASK3_DEFAULT_HUMIDITY_X10     427

#define TASK3_KEY1_LONG_PRESS_MS    1200U
#define TASK3_KEY_DEBOUNCE_MS       30U

typedef enum
{
    TASK3_VIEW_LIVE = 0,
    TASK3_VIEW_HISTORY = 1
} task3_view_mode_t;

typedef struct
{
    int16_t temperature_x10;
    uint16_t humidity_x10;
    uint32_t sequence;
} task3_sample_t;

typedef struct
{
    bool display_enabled;
    task3_view_mode_t view_mode;
    uint16_t history_offset;
    bool web_enabled;
} task3_app_state_t;

typedef enum
{
    TASK3_KEY_EVENT_NONE = 0,
    TASK3_KEY_EVENT_SHORT_PRESS_1,
    TASK3_KEY_EVENT_LONG_PRESS_1,
    TASK3_KEY_EVENT_SHORT_PRESS_2,
    TASK3_KEY_EVENT_SHORT_PRESS_3
} task3_key_event_t;

task3_key_event_t task3_keys_update(uint8_t button_mask, uint32_t system_ms);

#endif
