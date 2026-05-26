#ifndef TASK3_KEYS_H
#define TASK3_KEYS_H

#include "task3.h"

void task3_keys_init(void);
uint8_t task3_keys_sample_button_mask(void);
task3_key_event_t task3_keys_update(uint8_t button_mask, uint32_t system_ms);

#endif
