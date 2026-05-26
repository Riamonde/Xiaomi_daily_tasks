#ifndef TASK3_HISTORY_H
#define TASK3_HISTORY_H

#include "task3.h"

void task3_history_init(void);
bool task3_history_push(const task3_sample_t *sample);
bool task3_history_move_prev(void);
bool task3_history_move_next(void);
bool task3_history_get_current(task3_sample_t *sample_out);
uint16_t task3_history_count(void);
uint16_t task3_history_cursor(void);

#endif
