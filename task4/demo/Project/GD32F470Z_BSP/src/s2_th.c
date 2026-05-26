#include "i2c.h"
#include "s2_th.h"

static void delay_s2_th_ms(uint16_t count)
{
    uint16_t i;
    uint32_t decount;
    for(i = 0; i < count; i++)
    {
        for(decount = 0; decount < 50000; decount++)
        {
        }
    }
}

static void s2_th_sht3x_softreset(uint32_t i2c_periph, uint8_t i2c_addr)
{
    i2c_delay_byte_write(i2c_periph, i2c_addr, 0x30, 0xA2);
}

i2c_addr_def s2_th_init(uint8_t address)
{
    uint8_t i;
    i2c_addr_def e_address;

    e_address.flag = 0;
    e_address.periph = 0;
    e_address.addr = 0;

    for(i = 0; i < 4; i++)
    {
        e_address = get_board_address(address + i * 2);
        if(e_address.flag)
        {
            s2_th_sht3x_softreset(e_address.periph, e_address.addr);
            break;
        }
    }

    return e_address;
}

static uint8_t s2_th_sht3x_crc_cal(uint16_t dat)
{
    uint8_t i, t, temp;
    uint8_t crc_byte;

    crc_byte = 0xFF;
    temp = (dat >> 8) & 0xFF;

    for(t = 0; t < 2; t++)
    {
        crc_byte ^= temp;
        for(i = 0; i < 8; i++)
        {
            if(crc_byte & 0x80)
            {
                crc_byte <<= 1;
                crc_byte ^= 0x31;
            }
            else
            {
                crc_byte <<= 1;
            }
        }

        if(t == 0)
        {
            temp = dat & 0xFF;
        }
    }

    return crc_byte;
}

s2_th_para s2_th_read_sht3x(uint32_t i2c_periph, uint8_t i2c_addr)
{
    uint8_t th_value[6];
    uint16_t tmp;
    s2_th_para th_para;

    th_para.temperature = 0.0f;
    th_para.humidity = 0.0f;

    /* SHT3x 高重复性测量命令：0x2C 0x0D */
    i2c_delay_byte_write(i2c_periph, i2c_addr, 0x2C, 0x0D);
    delay_s2_th_ms(100);
    i2c_delay_read(i2c_periph, i2c_addr, 0x00, th_value, 6);

    tmp = ((uint16_t)th_value[0] << 8) + th_value[1];
    if(s2_th_sht3x_crc_cal(tmp) == th_value[2])
    {
        th_para.temperature = (float)tmp * 175.0f / 65535.0f - 45.0f;
    }

    tmp = ((uint16_t)th_value[3] << 8) + th_value[4];
    if(s2_th_sht3x_crc_cal(tmp) == th_value[5])
    {
        th_para.humidity = (float)tmp * 100.0f / 65535.0f;
    }

    return th_para;
}
