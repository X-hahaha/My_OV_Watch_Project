#ifndef __IIC_HAL_H__   
#define __IIC_HAL_H__   

#include "main.h"
#include "stdint.h"
#include "delay.h"
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

typedef struct 
{
    GPIO_TypeDef* IIC_SDA_PORT;
    GPIO_TypeDef* IIC_SCL_PORT;
    uint16_t IIC_SDA_PIN;
    uint16_t IIC_SCL_PIN;
    SemaphoreHandle_t IIC_Mutex;
    uint8_t Initialized;
}IIC_Bus_t;


/* 错误码必须为负值：IIC_Read_One_Byte 的返回值高字节段复用为数据(0~255)，
   正的错误码会与合法数据混叠，无法区分 */
typedef enum
{
    IIC_TIMEOUT = -3,
    IIC_NotACK = -2,
    IIC_ERROR = -1,
    IIC_SUCCESS = 0
}IIC_state_t;

#define IIC_CLK_EN(SDA_PORT, SCL_PORT)   do{\
                                __HAL_RCC_##SDA_PORT##_CLK_ENABLE();\
                                __HAL_RCC_##SCL_PORT##_CLK_ENABLE();\
                                }while(0)


void IICBus_Port_Init(IIC_Bus_t* IIC_Bus);
void IIC_Start(IIC_Bus_t* IIC_Bus);
void IIC_Stop(IIC_Bus_t* IIC_Bus);
int16_t IICWaitAck(IIC_Bus_t* IIC_Bus);
void IIC_SendACK(IIC_Bus_t* IIC_Bus);
void IIC_SendNACK(IIC_Bus_t* IIC_Bus);
void IIC_SendByte(IIC_Bus_t* IIC_Bus, uint8_t byte);
uint8_t IIC_ReceiveByte(IIC_Bus_t* IIC_Bus);

int16_t IIC_Write_One_Byte(IIC_Bus_t* IIC_Bus, uint8_t device_address, uint8_t reg,uint8_t byte);
int16_t IIC_Write_Multi_Bytes(IIC_Bus_t* IIC_Bus, uint8_t device_address, uint8_t reg,uint8_t* bytes, uint8_t byte_num);
int16_t IIC_Read_One_Byte(IIC_Bus_t* IIC_Bus, uint8_t device_address, uint8_t reg);
int16_t IIC_Read_Multi_Bytes(IIC_Bus_t* IIC_Bus, uint8_t device_address, uint8_t reg,uint8_t* buff, uint8_t num);



void IIC_Mutex_Init(IIC_Bus_t* IIC_Bus);
void IIC_Mutex_Lock(IIC_Bus_t* IIC_Bus);
void IIC_Mutex_Unlock(IIC_Bus_t* IIC_Bus);

int16_t IIC_CALL(IIC_Bus_t* IIC_Bus, uint8_t device_address, uint8_t timeout_ms);
#endif