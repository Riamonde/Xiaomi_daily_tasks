#ifndef TASK3_DISPLAY_H
#define TASK3_DISPLAY_H

#include "task3.h"

void task3_display_init(void);
void task3_display_set_enabled(bool enabled);
bool task3_display_is_enabled(void);
void task3_display_format_digits(const task3_sample_t *sample, char digits_out[5]);
void task3_display_show_sample(const task3_sample_t *sample);

#endif
