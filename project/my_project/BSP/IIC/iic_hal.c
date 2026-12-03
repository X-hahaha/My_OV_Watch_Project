#include "iic_hal.h"

#ifdef APP_USE_FREERTOS
    #define IIC_DELAY_MS(x) vTaskDelay(pdMS_TO_TICKS(x))
#else 
    #define IIC_DELAY_MS(x) HAL_Delay(x)
#endif


void IIC_Mutex_Init(IIC_Bus_t* IIC_Bus)
{
    if(xTaskGetSchedulerState() == taskSCHEDULER_RUNNING && IIC_Bus->IIC_Mutex == NULL) IIC_Bus->IIC_Mutex = xSemaphoreCreateMutex();
    else return;
}

void IIC_Mutex_Lock(IIC_Bus_t* IIC_Bus)
{
    if(xTaskGetSchedulerState() == taskSCHEDULER_RUNNING) 
    {
        if(IIC_Bus->IIC_Mutex == NULL)
        {
            IIC_Mutex_Init(IIC_Bus);
        }
        xSemaphoreTake(IIC_Bus->IIC_Mutex, portMAX_DELAY);
    }
    else 
    {
        return;
    }
}

void IIC_Mutex_Unlock(IIC_Bus_t* bus)
{
    if(xTaskGetSchedulerState() == taskSCHEDULER_RUNNING && bus->IIC_Mutex != NULL)
    {
        xSemaphoreGive(bus->IIC_Mutex);                  // NULL 时直接不操作，绝不建锁
    }
    else
    {
        return;
    }
}

/*整体逻辑：拉低SCL变换SDA，拉高SCL，监听SDA*/

static void SDA_Output(IIC_Bus_t* IIC_Bus, uint8_t val)
{
    if(val)
    {
        IIC_Bus->IIC_SDA_PORT->BSRR = IIC_Bus->IIC_SDA_PIN;
    }
    else
    {
        IIC_Bus->IIC_SDA_PORT->BSRR = (uint32_t)(IIC_Bus->IIC_SDA_PIN << 16);
    }
}

static void SCL_Output(IIC_Bus_t* IIC_Bus, uint8_t val)
{
    if(val)
    {
        IIC_Bus->IIC_SCL_PORT->BSRR = IIC_Bus->IIC_SCL_PIN;
    }
    else
    {
        IIC_Bus->IIC_SCL_PORT->BSRR = (uint32_t)(IIC_Bus->IIC_SCL_PIN << 16);
    }
}

static void SDA_Input_Mode(IIC_Bus_t* IIC_Bus)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin = IIC_Bus->IIC_SDA_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(IIC_Bus->IIC_SDA_PORT, &GPIO_InitStruct);
}

static void SDA_Output_Mode(IIC_Bus_t* IIC_Bus)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin = IIC_Bus->IIC_SDA_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_OD;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;   
    HAL_GPIO_Init(IIC_Bus->IIC_SDA_PORT, &GPIO_InitStruct);
}

static uint8_t SDA_Input(IIC_Bus_t* IIC_Bus)
{
    return (uint8_t)HAL_GPIO_ReadPin(IIC_Bus->IIC_SDA_PORT, IIC_Bus->IIC_SDA_PIN);
}


void IIC_Start(IIC_Bus_t* IIC_Bus)
{
    SDA_Output(IIC_Bus, 1);
    delay_us(2);
    SCL_Output(IIC_Bus, 1);
    delay_us(1);
    SDA_Output(IIC_Bus, 0);
    delay_us(1);
    SCL_Output(IIC_Bus, 0);
    delay_us(1);
}

void IIC_Stop(IIC_Bus_t* IIC_Bus)
{
    SCL_Output(IIC_Bus, 0);
    delay_us(2);
    SDA_Output(IIC_Bus, 0);
    delay_us(1);
    SCL_Output(IIC_Bus, 1);
    delay_us(1);    
    SDA_Output(IIC_Bus, 1);
    delay_us(1);
}

int16_t IICWaitAck(IIC_Bus_t* IIC_Bus)
{
    uint8_t timeout = 5;
    SCL_Output(IIC_Bus, 0);
    delay_us(1);
    SDA_Input_Mode(IIC_Bus);
    SCL_Output(IIC_Bus, 1);
    while(SDA_Input(IIC_Bus))
    {
        timeout--;
        delay_us(1);
        if(timeout == 0)
        {
            SDA_Output_Mode(IIC_Bus);
            IIC_Stop(IIC_Bus);
            delay_us(1);
            return IIC_NotACK;
        }
    }
    SDA_Output_Mode(IIC_Bus);
    SCL_Output(IIC_Bus, 0);
    delay_us(2);
    return IIC_SUCCESS;
}
void IIC_SendACK(IIC_Bus_t* IIC_Bus)
{
    SCL_Output(IIC_Bus, 0);
    delay_us(1);
    SDA_Output(IIC_Bus, 0);
    delay_us(1);
    SCL_Output(IIC_Bus, 1);
    delay_us(1);
    SCL_Output(IIC_Bus, 0);
}
void IIC_SendNACK(IIC_Bus_t* IIC_Bus)
{
    SCL_Output(IIC_Bus, 0);
    delay_us(1);
    SDA_Output(IIC_Bus, 1);
    delay_us(1);
    SCL_Output(IIC_Bus, 1);
    delay_us(1);
    SCL_Output(IIC_Bus, 0);
    delay_us(1);    
}

void IIC_SendByte(IIC_Bus_t* IIC_Bus, uint8_t byte)
{
    for(uint8_t i = 0; i < 8; i++)
    {
        SCL_Output(IIC_Bus, 0);
        delay_us(1);
        SDA_Output(IIC_Bus, (byte << i) & (0x80));
        delay_us(1);
        SCL_Output(IIC_Bus, 1);
        delay_us(1);
    }
    SCL_Output(IIC_Bus, 0);
    delay_us(1);    
}

uint8_t IIC_ReceiveByte(IIC_Bus_t* IIC_Bus)
{
    uint8_t rec_byte = 0;

    SDA_Input_Mode(IIC_Bus);
    for(uint8_t i = 0; i < 8; i++)
    {
        SCL_Output(IIC_Bus, 0);
        delay_us(1);
        SCL_Output(IIC_Bus, 1);
        delay_us(1);
        rec_byte |= (SDA_Input(IIC_Bus) << (7 - i));
    }
    SCL_Output(IIC_Bus, 0);
    delay_us(1);
    SDA_Output_Mode(IIC_Bus);
    return rec_byte;
}

int16_t IIC_Write_One_Byte(IIC_Bus_t* IIC_Bus, uint8_t device_address, uint8_t reg,uint8_t byte)
{
    IIC_Mutex_Lock(IIC_Bus);

    IIC_Start(IIC_Bus);
    IIC_SendByte(IIC_Bus, (device_address << 1));
    if(IICWaitAck(IIC_Bus) == IIC_NotACK)
    {
        IIC_Stop(IIC_Bus);
        IIC_Mutex_Unlock(IIC_Bus);
        return IIC_NotACK;
    }
    IIC_SendByte(IIC_Bus, reg);
    if(IICWaitAck(IIC_Bus) == IIC_NotACK)
    {
        IIC_Stop(IIC_Bus);
        IIC_Mutex_Unlock(IIC_Bus);
        return IIC_NotACK;
    }
    IIC_SendByte(IIC_Bus, byte);
    if(IICWaitAck(IIC_Bus) == IIC_NotACK)
    {
        IIC_Stop(IIC_Bus);
        IIC_Mutex_Unlock(IIC_Bus);
        return IIC_NotACK;
    }
    IIC_Stop(IIC_Bus);
    IIC_Mutex_Unlock(IIC_Bus);
    return IIC_SUCCESS;
}

int16_t IIC_Write_Multi_Bytes(IIC_Bus_t* IIC_Bus, uint8_t device_address, uint8_t reg,uint8_t* bytes, uint8_t byte_num)
{
    IIC_Mutex_Lock(IIC_Bus);
    IIC_Start(IIC_Bus);
    IIC_SendByte(IIC_Bus, (device_address << 1));
    if(IICWaitAck(IIC_Bus) == IIC_NotACK)
    {
        IIC_Stop(IIC_Bus);
        IIC_Mutex_Unlock(IIC_Bus); 
        return IIC_NotACK;
    }
    IIC_SendByte(IIC_Bus, reg);
    if(IICWaitAck(IIC_Bus) == IIC_NotACK)
    {
        IIC_Stop(IIC_Bus);
        IIC_Mutex_Unlock(IIC_Bus); 
        return IIC_NotACK;
    }
    for(uint8_t i = 0; i < byte_num; i++)
    {
        IIC_SendByte(IIC_Bus, bytes[i]);    
        if(IICWaitAck(IIC_Bus) == IIC_NotACK)
        {
            IIC_Stop(IIC_Bus);
            IIC_Mutex_Unlock(IIC_Bus); 
            return IIC_NotACK;
        }
    }
    IIC_Stop(IIC_Bus);
    IIC_Mutex_Unlock(IIC_Bus); 
    return IIC_SUCCESS;
}
int16_t IIC_Read_One_Byte(IIC_Bus_t* IIC_Bus, uint8_t device_address, uint8_t reg)
{
    uint8_t rec_byte = 0;
    IIC_Mutex_Lock(IIC_Bus);
    IIC_Start(IIC_Bus);
    IIC_SendByte(IIC_Bus, (device_address << 1));
    if(IICWaitAck(IIC_Bus) == IIC_NotACK)
    {
        IIC_Stop(IIC_Bus);
        IIC_Mutex_Unlock(IIC_Bus); 
        return IIC_NotACK;
    }
    IIC_SendByte(IIC_Bus, reg);
    if(IICWaitAck(IIC_Bus) == IIC_NotACK)
    {
        IIC_Stop(IIC_Bus);
        IIC_Mutex_Unlock(IIC_Bus);     
        return IIC_NotACK;
    }

    IIC_Start(IIC_Bus);
    IIC_SendByte(IIC_Bus, (device_address << 1) | 0x01);
    if(IICWaitAck(IIC_Bus) == IIC_NotACK)
    {
        IIC_Stop(IIC_Bus);
        IIC_Mutex_Unlock(IIC_Bus);     
        return IIC_NotACK;
    }
    rec_byte = IIC_ReceiveByte(IIC_Bus);
    IIC_SendNACK(IIC_Bus);
    IIC_Stop(IIC_Bus);
    IIC_Mutex_Unlock(IIC_Bus);     
    return rec_byte;
}

int16_t IIC_Read_Multi_Bytes(IIC_Bus_t* IIC_Bus, uint8_t device_address, uint8_t reg,uint8_t* buff, uint8_t num)
{
    IIC_Mutex_Lock(IIC_Bus);
    IIC_Start(IIC_Bus);
    IIC_SendByte(IIC_Bus, (device_address << 1));
    if(IICWaitAck(IIC_Bus) == IIC_NotACK)
    {
        IIC_Stop(IIC_Bus);
        IIC_Mutex_Unlock(IIC_Bus); 
        return IIC_NotACK;
    }
    IIC_SendByte(IIC_Bus, reg);
    if(IICWaitAck(IIC_Bus) == IIC_NotACK)
    {
        IIC_Stop(IIC_Bus);
        IIC_Mutex_Unlock(IIC_Bus);     
        return IIC_NotACK;
    }

    IIC_Start(IIC_Bus);
    IIC_SendByte(IIC_Bus, (device_address << 1) | 0x01);
    if(IICWaitAck(IIC_Bus) == IIC_NotACK)
    {
        IIC_Stop(IIC_Bus);
        IIC_Mutex_Unlock(IIC_Bus);     
        return IIC_NotACK;
    }
    for(uint8_t i = 0; i < num; i++)
    {
        buff[i] = IIC_ReceiveByte(IIC_Bus);
        if(i < num - 1)
        {
            IIC_SendACK(IIC_Bus);
        }

    }
    IIC_SendNACK(IIC_Bus);
    IIC_Stop(IIC_Bus);
    IIC_Mutex_Unlock(IIC_Bus);     
    return IIC_SUCCESS;
}

int16_t IIC_CALL(IIC_Bus_t* IIC_Bus, uint8_t device_address, uint8_t timeout_ms)
{
    uint8_t timeout = 0;
    IIC_Mutex_Lock(IIC_Bus);
    
    do
    {
        IIC_Start(IIC_Bus);
        if(timeout > timeout_ms)
        {
            IIC_Mutex_Unlock(IIC_Bus);
            return IIC_TIMEOUT;
        }
        timeout += 5;
        IIC_Mutex_Unlock(IIC_Bus);
        if(xTaskGetSchedulerState() == taskSCHEDULER_NOT_STARTED) HAL_Delay(5);
        else IIC_DELAY_MS(5);
        IIC_Mutex_Lock(IIC_Bus);
        IIC_SendByte(IIC_Bus, (device_address << 1));
    } while (IICWaitAck(IIC_Bus) == IIC_NotACK);  /* 循环发送起始条件加器件地址等待应答，如若应答则代表数据已经成功写进了*/
    IIC_Stop(IIC_Bus);
    IIC_Mutex_Unlock(IIC_Bus);
    return IIC_SUCCESS;
}


/**
 * @brief 初始化IIC总线，配置SDA和SCL引脚为开漏输出，上拉输入
 * 
 * @param IIC_Bus IIC总线结构体指针
 */
void IICBus_Port_Init(IIC_Bus_t* IIC_Bus)
{
    IIC_Mutex_Init(IIC_Bus);
    if(IIC_Bus->Initialized == 0) 
    {
        GPIO_InitTypeDef GPIO_InitStruct = {0};
        GPIO_InitStruct.Pin = IIC_Bus->IIC_SDA_PIN;
        GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_OD;
        GPIO_InitStruct.Pull = GPIO_PULLUP;
        GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
        HAL_GPIO_Init(IIC_Bus->IIC_SDA_PORT, &GPIO_InitStruct);
        GPIO_InitStruct.Pin = IIC_Bus->IIC_SCL_PIN;
        HAL_GPIO_Init(IIC_Bus->IIC_SCL_PORT, &GPIO_InitStruct);
        IIC_Bus->Initialized = 1;
    }
}