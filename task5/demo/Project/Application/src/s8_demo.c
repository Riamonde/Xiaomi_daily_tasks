/*************************************************************************************************************
功能:     每秒读取一次温湿度传感器的数值，并通过串口进行打印
版本:     2024-4-16 V1.0
修改记录: 无
作者:     ZZZ
文件格式: GB2312
*************************************************************************************************************/

#include "gd32f4xx.h"
#include "gd32f470z_eval.h"
#include "s8_demo.h"
#include "i2c.h"
#include "stdio.h"
#include "string.h"
#include "s8.h"

/* 定时器相关变量 */
static volatile uint16_t delay_count = 0;                 //延时计数
static volatile uint16_t time_count = 0;                  //1s定时计数
static volatile uint8_t  second_flag = 0;                 //时间标志

/* 打印缓冲区 */
uint8_t   print_buffer[100];

/* S8 设备地址 */
i2c_addr_def s8_addr;

/////////////////////////////////////////////////////////////////////////////////////////////////////////////
static void float_to_fixed3(char *dst, size_t dst_size, float value) {
  long scaled = (long)(value * 1000.0f);
  long integer = scaled / 1000;
  long frac = scaled % 1000;

  if (frac < 0) {
    frac = -frac;
  }

  snprintf(dst, dst_size, "%ld.%03ld", integer, frac);
}

int main(void)
{
	nvic_priority_group_set(NVIC_PRIGROUP_PRE4_SUB0);

	gd_eval_com_init(EVAL_COM0);

	timer3_init();
	init_i2c();

	s8_addr = s8_init(TH_ADDRESS_S8);

	while(1)
	{
		if(second_flag) //默认每300ms执行一次
		{
			second_flag = 0;
			if(s8_addr.flag)
			{
				s8_para s8_value;
				s8_value.temperature = 0;
				s8_value.humidity = 0;
				s8_value = s8_read_sht3x(s8_addr.periph,s8_addr.addr);
				{
					char tmp[32];
					float_to_fixed3(tmp, sizeof(tmp), s8_value.temperature);
					snprintf((char *)print_buffer, sizeof(print_buffer), "temperature = %s\r\n", tmp);
					debug_printf(EVAL_COM0, (char *)print_buffer);
				}
				{
					char tmp[32];
					float_to_fixed3(tmp, sizeof(tmp), s8_value.humidity);
					snprintf((char *)print_buffer, sizeof(print_buffer), "humidity = %s\r\n", tmp);
					debug_printf(EVAL_COM0, (char *)print_buffer);
				}
			}
			else
			{
				sprintf((char *)print_buffer,(const char*)"找不到S8子板\r\n");
				debug_printf(EVAL_COM0,(char*)print_buffer);
			}
		}
	}

}


/***********************************************************************************************************
//timer3 init 1ms定时
************************************************************************************************************/
void timer3_init(void)
{
	timer_parameter_struct timer_init_struct;

	rcu_periph_clock_enable(RCU_TIMER3);

	timer_deinit(TIMER3);
	timer_init_struct.prescaler			= 4199;
	timer_init_struct.period			= 20;
	timer_init_struct.alignedmode		= TIMER_COUNTER_EDGE;
	timer_init_struct.counterdirection	= TIMER_COUNTER_UP;
	timer_init_struct.clockdivision		= TIMER_CKDIV_DIV1;
	timer_init_struct.repetitioncounter = 0;
	timer_init(TIMER3, &timer_init_struct);

	nvic_irq_enable(TIMER3_IRQn, 1, 1);
	timer_interrupt_enable(TIMER3, TIMER_INT_UP);
	timer_enable(TIMER3);
}



/********************************************************************************************************
延时ms函数
*********************************************************************************************************/
void delay_ms(uint16_t mstime)
{
     delay_count = mstime;
     while(delay_count)
		 {
		 }
}


/********************************************************************************************************
串口发送函数
*********************************************************************************************************/
uint16_t uart_print(uint32_t usart_periph, uint8_t *data, uint16_t len)
{
	uint8_t i;
	for(i = 0; i < len; i++)
	{
		while(usart_flag_get(usart_periph, USART_FLAG_TC) == RESET);
		usart_data_transmit(usart_periph, data[i]);
	}
	while(usart_flag_get(usart_periph, USART_FLAG_TC) == RESET);
	return len;
}

/********************************************************************************************************
调试串口发送函数
*********************************************************************************************************/
void debug_printf(uint32_t usart_periph,char *string)
{
	uint8_t  buffer[100];
	uint16_t len;

	len = strlen(string);
	strncpy((char*)buffer,string,len);
	uart_print(usart_periph,buffer,len);
}
/********************************************************************************************************
1ms定时中断服务函数
*********************************************************************************************************/
void TIMER3_IRQHandler(void)
{
	if(timer_interrupt_flag_get(TIMER3, TIMER_INT_FLAG_UP))
	{
		timer_interrupt_flag_clear(TIMER3, TIMER_INT_FLAG_UP);

		if(delay_count > 0)
			delay_count--;

		if(time_count++ >= 300)
		{
			time_count = 0;
			second_flag = 1;
		}
	}
}