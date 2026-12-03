#include "BL24C02.h"
#include "main.h"

static IIC_Bus_t BL24C02_IIC_Bus = {
            .IIC_SDA_PORT = PROM_SDA_GPIO_Port, 
            .IIC_SCL_PORT = PROM_SCL_GPIO_Port, 
            .IIC_SDA_PIN = PROM_SDA_Pin, 
            .IIC_SCL_PIN = PROM_SCL_Pin,
            .IIC_Mutex = NULL
        };


BL24C02_Status_t BL24C02_Write(uint8_t addr,uint8_t length,uint8_t *buff)
{
    if(IIC_Write_Multi_Bytes(&BL24C02_IIC_Bus, BL_ADDRESS, addr, buff, length) == IIC_SUCCESS)
    {
        if(IIC_CALL(&BL24C02_IIC_Bus, BL_ADDRESS, 20) == IIC_SUCCESS)
        {
            return BL24C02_SUCCESS;
        }
    }
    return BL24C02_ERROR;

}

BL24C02_Status_t BL24C02_Read(uint8_t addr, uint8_t length, uint8_t *buff)
{
    if(IIC_Read_Multi_Bytes(&BL24C02_IIC_Bus, BL_ADDRESS, addr, buff, length) == IIC_SUCCESS)
    {
        return BL24C02_SUCCESS;
    }
    else
    {
        return BL24C02_ERROR;
    }
}

void BL24C02_Init(void)
{
	IICBus_Port_Init(&BL24C02_IIC_Bus);
}
