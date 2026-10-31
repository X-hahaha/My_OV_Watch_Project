#include "main.h"
#include "iic_hal.h"
#include "HeartRate.h"

//目前只使用了HRS1连续模式没有使用HRS2脉冲模式，未使用中断

IIC_Bus_t HeartRate_IIC_Bus = 
{
    .IIC_SCL_PIN = SENSOR_SCL_Pin,
    .IIC_SDA_PIN = SENSOR_SDA_Pin,
    .IIC_SCL_PORT = SENSOR_SCL_GPIO_Port,
    .IIC_SDA_PORT = SENSOR_SDA_GPIO_Port,
};


static HeartRate_Status_t  HeartRate_ReadReg(uint8_t RegAddr, uint8_t *buff, uint8_t num)
{
	if(IIC_Read_Multi_Bytes(&HeartRate_IIC_Bus, HeartRate_I2C_ADDR, RegAddr, buff, num) == IIC_SUCCESS)
	{
		return HeartRate_SUCCESS;
	}
	return HeartRate_CONNECT_ERROR;
}

static HeartRate_Status_t  HeartRate_WriteReg(uint8_t RegAddr, uint8_t Data)
{
    if(IIC_Write_One_Byte(&HeartRate_IIC_Bus, HeartRate_I2C_ADDR, RegAddr, Data) == IIC_SUCCESS)
    {
        return HeartRate_SUCCESS;
    }
    return HeartRate_CONNECT_ERROR;
}

HeartRate_Status_t HeartRate_Get_ID(uint8_t *id)
{
    if(id == NULL) return HeartRate_ARGU_ERROR;
	if(HeartRate_ReadReg(HeartRate_REG_PID, id, 1) == HeartRate_SUCCESS)
    {
        return HeartRate_SUCCESS;
    }
    return HeartRate_CONNECT_ERROR;
}

HeartRate_Status_t HeartRate_Init(void)
{
    uint8_t id = 0;
    uint8_t tem = 0;
    if(HeartRate_Get_ID(&id) != HeartRate_SUCCESS) return HeartRate_CONNECT_ERROR;
    if(id != HeartRate_PID_VALUE) return HeartRate_INIT_ERROR;

    if(HeartRate_WriteReg(HeartRate_REG_SOFT_RESET, HeartRate_SOFT_RESET_VALUE) != HeartRate_SUCCESS)//软件复位
    {
        return HeartRate_CONNECT_ERROR;
    }

    delay_ms(1);
    
    if(HeartRate_WriteReg(HeartRate_REG_CONFIGURE, HeartRate_CONF_HRS1_EN) != HeartRate_SUCCESS)//使能HRS1
    {
        return HeartRate_CONNECT_ERROR;
    }
    if(HeartRate_WriteReg(HeartRate_REG_HRS1_CTRL, HeartRate_CFG_HRS1_WATCH_2) != HeartRate_SUCCESS)//HRS1 GAIN =1, HRS1 RANGE =8, HRS1 FREQ = 2.62144MHz (1.5625ms), HRS1 RES = 16 bits, HRS1 mode
    {
        return HeartRate_CONNECT_ERROR;
    }
    if(HeartRate_WriteReg(HeartRate_REG_INT_CTRL, HeartRate_HRS2_DR_2P5MA) != HeartRate_SUCCESS)//LED1峰值电流限制为2.5mA
    {
        return HeartRate_CONNECT_ERROR;
    }
    if(HeartRate_ReadReg(HeartRate_REG_HRS1_CTRL, &tem, 1) != HeartRate_SUCCESS) //回读校验
    {
        return HeartRate_CONNECT_ERROR;
    }
    if(tem != HeartRate_CFG_HRS1_WATCH_2)
    {
        return HeartRate_INIT_ERROR;
    }

    return HeartRate_SUCCESS;
}

HeartRate_Status_t HeartRate_Enable(void)
{
    if(HeartRate_WriteReg(HeartRate_REG_CONFIGURE, HeartRate_CONF_HRS1_EN) != HeartRate_SUCCESS)//使能HRS1连续模式
    {
        return HeartRate_CONNECT_ERROR;
    }
	return HeartRate_SUCCESS;
}

HeartRate_Status_t HeartRate_Disable(void)
{
    if(HeartRate_WriteReg(HeartRate_REG_CONFIGURE, HeartRate_Default_VALUE) != HeartRate_SUCCESS)//默认值
    {
        return HeartRate_CONNECT_ERROR;
    }
	return HeartRate_SUCCESS;
}

HeartRate_Status_t HeartRate_Get_Value(uint16_t *data)
{
	uint8_t dat[2];
    if(data == NULL) return HeartRate_ARGU_ERROR;
	if(HeartRate_ReadReg(HeartRate_REG_HRS1_DATA0_L, dat, 2) != HeartRate_SUCCESS)
	{
		return HeartRate_CONNECT_ERROR;
	}
	if(data != NULL)
	{
		*data = (dat[1] << 8) | dat[0];
        return HeartRate_SUCCESS;
    }
    return HeartRate_ARGU_ERROR;    
}

