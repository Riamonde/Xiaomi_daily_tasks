/*************************************************************************************************************
 * task5: ICM-20608 attitude estimation
 * Hardware: U1P + S2(light + ICM-20608 six-axis + temperature/humidity)
 * Output: pitch / roll / yaw in [-180, 180) through UART 115200-8N1.
 *************************************************************************************************************/

#include "gd32f4xx.h"
#include "gd32f470z_eval.h"
#include "task5.h"
#include "i2c.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define SAMPLE_PERIOD_MS        10u
#define PRINT_DIVIDER           5u
#define CALIBRATION_SAMPLES     300u

#define ICM20608_ADDR0          0xD0u   /* 7-bit 0x68 shifted left */
#define ICM20608_ADDR1          0xD2u   /* 7-bit 0x69 shifted left */
#define ICM20608_WHO_AM_I       0x75u

#define REG_SMPLRT_DIV          0x19u
#define REG_CONFIG              0x1Au
#define REG_GYRO_CONFIG         0x1Bu
#define REG_ACCEL_CONFIG        0x1Cu
#define REG_ACCEL_CONFIG2       0x1Du
#define REG_LP_MODE_CFG         0x1Eu
#define REG_FIFO_EN             0x23u
#define REG_ACCEL_XOUT_H        0x3Bu
#define REG_PWR_MGMT_1          0x6Bu
#define REG_PWR_MGMT_2          0x6Cu

#define ACCEL_SCALE_16G         2048.0f
#define GYRO_SCALE_2000DPS      16.4f
#define RAD_TO_DEG              57.2957795f

#define KALMAN_Q_ANGLE          0.001f
#define KALMAN_Q_BIAS           0.003f
#define KALMAN_R_MEASURE        0.03f

#ifndef M_PI
#define M_PI                    3.14159265358979323846
#endif

/* Timer variables */
static volatile uint16_t delay_count = 0;
static volatile uint16_t sample_count = 0;
static volatile uint8_t sample_flag = 0;
static volatile uint32_t system_ms = 0;

/* Device state */
static i2c_addr_def imu_addr;
static uint8_t print_buffer[160];
static uint8_t print_divider = 0;

/* Raw and converted IMU data */
typedef struct
{
    float ax;
    float ay;
    float az;
    float gx;
    float gy;
    float gz;
} imu_data_t;

typedef struct
{
    float angle;
    float bias;
    float rate;
    float p00;
    float p01;
    float p10;
    float p11;
} kalman_t;

static kalman_t pitch_filter;
static kalman_t roll_filter;
static float pitch = 0.0f;
static float roll = 0.0f;
static float yaw = 0.0f;
static float pitch_zero = 0.0f;
static float roll_zero = 0.0f;
static float gx_bias = 0.0f;
static float gy_bias = 0.0f;
static float gz_bias = 0.0f;

static uint8_t imu_find_and_init(void);
static void imu_write(uint8_t reg, uint8_t value);
static uint8_t imu_read(uint8_t reg, uint8_t *buffer, uint16_t len);
static uint8_t imu_read_data(imu_data_t *data);
static void calibrate_gyro_bias(void);
static void kalman_init(kalman_t *kf, float angle);
static float kalman_update(kalman_t *kf, float new_angle, float new_rate, float dt);
static float normalize_angle(float angle);
static void compute_accel_angles(const imu_data_t *data, float *pitch_acc, float *roll_acc);
static void print_scaled_angle(const char *name, float value, char *dst, uint16_t dst_size);
static void print_attitude(void);

int main(void)
{
    imu_data_t data;
    float pitch_acc;
    float roll_acc;
    float dt = (float)SAMPLE_PERIOD_MS / 1000.0f;

    nvic_priority_group_set(NVIC_PRIGROUP_PRE4_SUB0);
    gd_eval_com_init(EVAL_COM0);
    timer3_init();
    init_i2c();

    debug_printf(EVAL_COM0, "\r\ntask5 ICM-20608 attitude start\r\n");

    if(!imu_find_and_init())
    {
        debug_printf(EVAL_COM0, "ICM-20608 not found. Check S2 board and stack.\r\n");
        while(1)
        {
        }
    }

    debug_printf(EVAL_COM0, "ICM-20608 found, calibrating... keep still\r\n");
    calibrate_gyro_bias();
    debug_printf(EVAL_COM0, "gyro bias calibrated\r\n");

    if(imu_read_data(&data))
    {
        compute_accel_angles(&data, &pitch_acc, &roll_acc);
        pitch = pitch_acc;
        roll = roll_acc;
        yaw = 0.0f;
        pitch_zero = pitch;
        roll_zero = roll;
        kalman_init(&pitch_filter, pitch);
        kalman_init(&roll_filter, roll);
    }

    debug_printf(EVAL_COM0, "attitude zero set, format: pitch roll yaw (deg)\r\n");

    while(1)
    {
        if(sample_flag)
        {
            sample_flag = 0;

            if(imu_read_data(&data))
            {
                data.gx -= gx_bias;
                data.gy -= gy_bias;
                data.gz -= gz_bias;

                compute_accel_angles(&data, &pitch_acc, &roll_acc);

                /* Convention used here:
                 * pitch uses gyro Y + accel pitch observation.
                 * roll  uses gyro X + accel roll observation.
                 * yaw   uses gyro Z integration only.
                 */
                pitch = kalman_update(&pitch_filter, pitch_acc, data.gy, dt);
                roll = kalman_update(&roll_filter, roll_acc, data.gx, dt);
                yaw = normalize_angle(yaw + data.gz * dt);

                pitch = normalize_angle(pitch);
                roll = normalize_angle(roll);

                if(++print_divider >= PRINT_DIVIDER)
                {
                    print_divider = 0;
                    print_attitude();
                }
            }
            else
            {
                debug_printf(EVAL_COM0, "imu read failed\r\n");
            }
        }
    }
}

static uint8_t imu_find_and_init(void)
{
    uint8_t who = 0;

    imu_addr.flag = 0;
    imu_addr = get_board_address(ICM20608_ADDR0);
    if(!imu_addr.flag)
    {
        imu_addr = get_board_address(ICM20608_ADDR1);
    }

    if(!imu_addr.flag)
    {
        return 0;
    }

    if(imu_read(ICM20608_WHO_AM_I, &who, 1))
    {
        snprintf((char *)print_buffer, sizeof(print_buffer),
                 "ICM addr=0x%02X WHO_AM_I=0x%02X\r\n", imu_addr.addr, who);
        debug_printf(EVAL_COM0, (char *)print_buffer);
    }

    imu_write(REG_PWR_MGMT_1, 0x80);      /* reset */
    delay_ms(100);
    imu_write(REG_PWR_MGMT_1, 0x01);      /* clock auto/select PLL, sleep off */
    delay_ms(100);
    imu_write(REG_SMPLRT_DIV, 0x00);      /* output rate = internal sample rate */
    imu_write(REG_GYRO_CONFIG, 0x18);     /* +/-2000 dps */
    imu_write(REG_ACCEL_CONFIG, 0x18);    /* +/-16 g */
    imu_write(REG_CONFIG, 0x04);          /* gyro DLPF BW=20Hz */
    imu_write(REG_ACCEL_CONFIG2, 0x04);   /* accel DLPF BW=21.2Hz */
    imu_write(REG_PWR_MGMT_2, 0x00);      /* enable all accel + gyro axes */
    imu_write(REG_LP_MODE_CFG, 0x00);     /* low power off */
    imu_write(REG_FIFO_EN, 0x00);         /* FIFO off */

    return 1;
}

static void imu_write(uint8_t reg, uint8_t value)
{
    if(imu_addr.flag)
    {
        i2c_delay_byte_write(imu_addr.periph, imu_addr.addr, reg, value);
    }
}

static uint8_t imu_read(uint8_t reg, uint8_t *buffer, uint16_t len)
{
    if(!imu_addr.flag)
    {
        return 0;
    }
    return i2c_delay_read(imu_addr.periph, imu_addr.addr, reg, buffer, len);
}

static int16_t make_i16(uint8_t high, uint8_t low)
{
    return (int16_t)(((uint16_t)high << 8) | low);
}

static uint8_t imu_read_data(imu_data_t *data)
{
    uint8_t raw[14];
    int16_t ax_raw;
    int16_t ay_raw;
    int16_t az_raw;
    int16_t gx_raw;
    int16_t gy_raw;
    int16_t gz_raw;

    if(!imu_read(REG_ACCEL_XOUT_H, raw, sizeof(raw)))
    {
        return 0;
    }

    ax_raw = make_i16(raw[0], raw[1]);
    ay_raw = make_i16(raw[2], raw[3]);
    az_raw = make_i16(raw[4], raw[5]);
    gx_raw = make_i16(raw[8], raw[9]);
    gy_raw = make_i16(raw[10], raw[11]);
    gz_raw = make_i16(raw[12], raw[13]);

    data->ax = (float)ax_raw / ACCEL_SCALE_16G;
    data->ay = (float)ay_raw / ACCEL_SCALE_16G;
    data->az = (float)az_raw / ACCEL_SCALE_16G;
    data->gx = (float)gx_raw / GYRO_SCALE_2000DPS;
    data->gy = (float)gy_raw / GYRO_SCALE_2000DPS;
    data->gz = (float)gz_raw / GYRO_SCALE_2000DPS;

    return 1;
}

static void calibrate_gyro_bias(void)
{
    imu_data_t data;
    uint16_t count = 0;
    float gx_sum = 0.0f;
    float gy_sum = 0.0f;
    float gz_sum = 0.0f;

    while(count < CALIBRATION_SAMPLES)
    {
        if(sample_flag)
        {
            sample_flag = 0;
            if(imu_read_data(&data))
            {
                gx_sum += data.gx;
                gy_sum += data.gy;
                gz_sum += data.gz;
                count++;
            }
        }
    }

    gx_bias = gx_sum / (float)CALIBRATION_SAMPLES;
    gy_bias = gy_sum / (float)CALIBRATION_SAMPLES;
    gz_bias = gz_sum / (float)CALIBRATION_SAMPLES;
}

static void kalman_init(kalman_t *kf, float angle)
{
    kf->angle = angle;
    kf->bias = 0.0f;
    kf->rate = 0.0f;
    kf->p00 = 0.0f;
    kf->p01 = 0.0f;
    kf->p10 = 0.0f;
    kf->p11 = 0.0f;
}

static float kalman_update(kalman_t *kf, float new_angle, float new_rate, float dt)
{
    float s;
    float k0;
    float k1;
    float y;
    float p00_temp;
    float p01_temp;

    kf->rate = new_rate - kf->bias;
    kf->angle += dt * kf->rate;

    kf->p00 += dt * (dt * kf->p11 - kf->p01 - kf->p10 + KALMAN_Q_ANGLE);
    kf->p01 -= dt * kf->p11;
    kf->p10 -= dt * kf->p11;
    kf->p11 += KALMAN_Q_BIAS * dt;

    s = kf->p00 + KALMAN_R_MEASURE;
    k0 = kf->p00 / s;
    k1 = kf->p10 / s;

    y = new_angle - kf->angle;
    if(y > 180.0f)
    {
        y -= 360.0f;
    }
    else if(y < -180.0f)
    {
        y += 360.0f;
    }

    kf->angle += k0 * y;
    kf->bias += k1 * y;

    p00_temp = kf->p00;
    p01_temp = kf->p01;

    kf->p00 -= k0 * p00_temp;
    kf->p01 -= k0 * p01_temp;
    kf->p10 -= k1 * p00_temp;
    kf->p11 -= k1 * p01_temp;

    kf->angle = normalize_angle(kf->angle);
    return kf->angle;
}

static float normalize_angle(float angle)
{
    while(angle >= 180.0f)
    {
        angle -= 360.0f;
    }
    while(angle < -180.0f)
    {
        angle += 360.0f;
    }
    return angle;
}

static void compute_accel_angles(const imu_data_t *data, float *pitch_acc, float *roll_acc)
{
    float ax = data->ax;
    float ay = data->ay;
    float az = data->az;

    *pitch_acc = atan2f(-ax, sqrtf(ay * ay + az * az)) * RAD_TO_DEG;
    *roll_acc = atan2f(ay, az) * RAD_TO_DEG;
    *pitch_acc = normalize_angle(*pitch_acc);
    *roll_acc = normalize_angle(*roll_acc);
}

static void print_scaled_angle(const char *name, float value, char *dst, uint16_t dst_size)
{
    int32_t scaled;
    int32_t integer;
    int32_t frac;
    char sign = ' ';

    if(value < 0.0f)
    {
        sign = '-';
        value = -value;
    }

    scaled = (int32_t)(value * 100.0f + 0.5f);
    integer = scaled / 100;
    frac = scaled % 100;

    snprintf(dst, dst_size, "%s=%c%ld.%02ld", name, sign, (long)integer, (long)frac);
}

static void print_attitude(void)
{
    char p[32];
    char r[32];
    char y[32];
    float pitch_out = normalize_angle(pitch - pitch_zero);
    float roll_out = normalize_angle(roll - roll_zero);

    print_scaled_angle("pitch", pitch_out, p, sizeof(p));
    print_scaled_angle("roll", roll_out, r, sizeof(r));
    print_scaled_angle("yaw", yaw, y, sizeof(y));

    snprintf((char *)print_buffer, sizeof(print_buffer), "%s  %s  %s\r\n", p, r, y);
    debug_printf(EVAL_COM0, (char *)print_buffer);
}

void timer3_init(void)
{
    timer_parameter_struct timer_init_struct;

    rcu_periph_clock_enable(RCU_TIMER3);
    timer_deinit(TIMER3);
    timer_init_struct.prescaler = 4199;
    timer_init_struct.period = 20;
    timer_init_struct.alignedmode = TIMER_COUNTER_EDGE;
    timer_init_struct.counterdirection = TIMER_COUNTER_UP;
    timer_init_struct.clockdivision = TIMER_CKDIV_DIV1;
    timer_init_struct.repetitioncounter = 0;
    timer_init(TIMER3, &timer_init_struct);

    nvic_irq_enable(TIMER3_IRQn, 1, 1);
    timer_interrupt_enable(TIMER3, TIMER_INT_UP);
    timer_enable(TIMER3);
}

void delay_ms(uint16_t mstime)
{
    delay_count = mstime;
    while(delay_count)
    {
    }
}

uint16_t uart_print(uint32_t usart_periph, uint8_t *data, uint16_t len)
{
    uint16_t i;
    for(i = 0; i < len; i++)
    {
        while(usart_flag_get(usart_periph, USART_FLAG_TC) == RESET);
        usart_data_transmit(usart_periph, data[i]);
    }
    while(usart_flag_get(usart_periph, USART_FLAG_TC) == RESET);
    return len;
}

void debug_printf(uint32_t usart_periph, char *string)
{
    uint8_t buffer[160];
    uint16_t len = (uint16_t)strlen(string);
    if(len >= sizeof(buffer))
    {
        len = sizeof(buffer) - 1;
    }
    memcpy(buffer, string, len);
    uart_print(usart_periph, buffer, len);
}

void TIMER3_IRQHandler(void)
{
    if(timer_interrupt_flag_get(TIMER3, TIMER_INT_FLAG_UP))
    {
        timer_interrupt_flag_clear(TIMER3, TIMER_INT_FLAG_UP);
        system_ms++;

        if(delay_count > 0)
        {
            delay_count--;
        }

        if(sample_count++ >= SAMPLE_PERIOD_MS)
        {
            sample_count = 0;
            sample_flag = 1;
        }
    }
}
