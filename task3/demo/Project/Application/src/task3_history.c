#include "task3_history.h"
#include <string.h>

static task3_sample_t g_history[TASK3_HISTORY_CAPACITY];
static uint16_t g_history_count = 0U;
static uint16_t g_history_head = 0U;
static uint16_t g_history_cursor = 0U;

static uint16_t task3_history_index_of_cursor(void)
{
    if(g_history_count == 0U)
    {
        return 0U;
    }
    return (uint16_t)((g_history_head + TASK3_HISTORY_CAPACITY - g_history_cursor - 1U) % TASK3_HISTORY_CAPACITY);
}

void task3_history_init(void)
{
    memset(g_history, 0, sizeof(g_history));
    g_history_count = 0U;
    g_history_head = 0U;
    g_history_cursor = 0U;
}

bool task3_history_push(const task3_sample_t *sample)
{
    uint16_t old_count;

    if(sample == 0)
    {
        return false;
    }

    old_count = g_history_count;
    g_history[g_history_head] = *sample;
    g_history_head = (uint16_t)((g_history_head + 1U) % TASK3_HISTORY_CAPACITY);
    if(g_history_count < TASK3_HISTORY_CAPACITY)
    {
        g_history_count++;
    }

    if(old_count < TASK3_HISTORY_CAPACITY)
    {
        if(g_history_cursor < old_count)
        {
            g_history_cursor++;
        }
    }
    else if(g_history_cursor < (TASK3_HISTORY_CAPACITY - 1U))
    {
        g_history_cursor++;
    }

    return true;
}

bool task3_history_move_prev(void)
{
    if(g_history_cursor + 1U >= g_history_count)
    {
        return false;
    }
    g_history_cursor++;
    return true;
}

bool task3_history_move_next(void)
{
    if(g_history_cursor == 0U)
    {
        return false;
    }
    g_history_cursor--;
    return true;
}

bool task3_history_get_current(task3_sample_t *sample_out)
{
    uint16_t index;

    if((sample_out == 0) || (g_history_count == 0U))
    {
        return false;
    }

    index = task3_history_index_of_cursor();
    *sample_out = g_history[index];
    return true;
}

uint16_t task3_history_count(void)
{
    return g_history_count;
}

uint16_t task3_history_cursor(void)
{
    return g_history_cursor;
}
