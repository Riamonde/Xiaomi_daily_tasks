#include "task3_sensor.h"
#include "s8.h"
#include "i2c.h"

static i2c_addr_def g_s8_sensor_addr;
static uint32_t g_sequence = 0U;

void task3_sensor_init(void)
{
    g_s8_sensor_addr = s8_init(TH_ADDRESS_S8);
    g_sequence = 0U;
}

bool task3_sensor_read(task3_sample_t *sample)
{
    s8_para raw_sample = {
        (float)TASK3_DEFAULT_TEMPERATURE_X10 / 10.0f,
        (float)TASK3_DEFAULT_HUMIDITY_X10 / 10.0f
    };

    if(sample == 0)
    {
        return false;
    }

    if(!g_s8_sensor_addr.flag)
    {
        sample->temperature_x10 = TASK3_DEFAULT_TEMPERATURE_X10;
        sample->humidity_x10 = TASK3_DEFAULT_HUMIDITY_X10;
        sample->sequence = g_sequence++;
        return true;
    }

    raw_sample = s8_read_sht3x(g_s8_sensor_addr.periph, g_s8_sensor_addr.addr);
    sample->temperature_x10 = (int16_t)(raw_sample.temperature * 10.0f);
    sample->humidity_x10 = (uint16_t)(raw_sample.humidity * 10.0f);
    sample->sequence = g_sequence++;
    return true;
}

void task3_sensor_set_mock_sample(int16_t temperature_x10, uint16_t humidity_x10)
{
    (void)temperature_x10;
    (void)humidity_x10;
}
