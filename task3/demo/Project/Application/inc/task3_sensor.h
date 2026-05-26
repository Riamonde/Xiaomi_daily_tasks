#ifndef TASK3_SENSOR_H
#define TASK3_SENSOR_H

#include "task3.h"

void task3_sensor_init(void);
bool task3_sensor_read(task3_sample_t *sample);
void task3_sensor_set_mock_sample(int16_t temperature_x10, uint16_t humidity_x10);

#endif
