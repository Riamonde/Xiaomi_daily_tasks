#ifndef S2_TH_H
#define S2_TH_H

#include "i2c.h"

/*
 * 温湿度传感器地址。
 * 注意：压缩包里温湿度传感器 demo 位于 S8-DEMO，使用的是 SHT3x，I2C 地址 0x88。
 * 本工程按你的任务描述把它命名为 S2_TH。
 */
#define TH_ADDRESS_S2          0x88

typedef struct
{
    float temperature;
    float humidity;
} s2_th_para;

i2c_addr_def s2_th_init(uint8_t address);
s2_th_para s2_th_read_sht3x(uint32_t i2c_periph, uint8_t i2c_addr);

#endif
