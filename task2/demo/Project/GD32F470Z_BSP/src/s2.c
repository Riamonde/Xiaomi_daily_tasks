#include "i2c.h"
#include "s2.h"

/*********************************************************************************************
函数名:      delay_s2_ms
功能:        s2子板延时函数
入口参数:    count
出口参数:    无
返回值：     无
作者：       ZZZ
日期:        2023/4/1
**********************************************************************************************/
void delay_s2_ms(uint16_t count)
{
	uint16_t i;
	uint32_t decount;
	for(i=0;i<count;i++)
	{
		for(decount=0;decount<50000;decount++)
		{
		}	
	}	 
}

/*********************************************************************************************
函数名:      s2_init_bh1750
功能:        初始化bh1759
入口参数:    i2c_periph:i2c口   i2c_addr:i2c地址
出口参数:    无
返回值：     无
作者：       ZZZ
日期:        2023/4/1
**********************************************************************************************/
void s2_init_bh1750(uint32_t i2c_periph,uint8_t i2c_addr)
{
     i2c_cmd_write(i2c_periph,i2c_addr,0x01);
}

/*********************************************************************************************************
函数名:     s2_init
入口参数:   i2c初始地址 address 
出口参数:   无 
返回值:     i2c_addr_def定义结构体
作者:       zzz
日期:       2023/4/1
调用描述:   得到s2 i2c地址,若器件不存在则结构体flag值为0,若存在则初始化芯片置结构体flag值为1
**********************************************************************************************************/
i2c_addr_def s2_init(uint8_t address)
{
	i2c_addr_def e_addess;   
	e_addess.flag = 0; 
	if(address == S1_ADDRESS_S2)
	{
		e_addess = get_board_address(S1_ADDRESS_S2);  
		if(e_addess.flag != 1)	
		{
			e_addess = get_board_address(S2_ADDRESS_S2);	
		}			
		if(e_addess.flag)	
		{
			s2_init_bh1750(e_addess.periph,e_addess.addr);
		}					 
	}

	return e_addess;		 
}
/*********************************************************************************************
函数名:      s2_read_bh1750_value
功能:        读取光照度  
入口参数:    2c_periph:i2c口   i2c_addr:i2c地址
出口参数:    无
返回值：     float ss单精度值
作者：       ZZZ
日期:        2023/4/1
调用描述:    读取bh1750的光照强度值
**********************************************************************************************/
float s2_read_bh1750_value(uint32_t i2c_periph,uint8_t i2c_addr)
{	
	uint16_t tmp;
	uint8_t ss_value[2];
	float ss;

	i2c_cmd_write(i2c_periph,i2c_addr,0x01);
	i2c_cmd_write(i2c_periph,i2c_addr,0x10);
	delay_s2_ms(200);
	i2c_direct_read(i2c_periph,i2c_addr,ss_value,2);
	tmp = (ss_value[0]<<8) + ss_value[1];
	ss = (float)tmp*10/12;

	return ss;
}



