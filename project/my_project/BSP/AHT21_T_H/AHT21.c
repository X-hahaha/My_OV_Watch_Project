#include "main.h"
#include "iic_hal.h"
#include "AHT21.h"


#ifdef APP_USE_FREERTOS
    #include "FreeRTOS.h"
    #include "task.h"
    #define AHT21_DELAY_MS(x) vTaskDelay(pdMS_TO_TICKS(x))
#else 
    #define AHT21_DELAY_MS(x) HAL_Delay(x)
#endif

IIC_Bus_t AHT21_IIC_Bus = 
{
    .IIC_SCL_PIN = SENSOR_SCL_Pin,
    .IIC_SDA_PIN = SENSOR_SDA_Pin,
    .IIC_SCL_PORT = SENSOR_SCL_GPIO_Port,
    .IIC_SDA_PORT = SENSOR_SDA_GPIO_Port,
};

AHT21_Status_t AHT_Read_Status(uint8_t *status)
{
    if(!status) return AHT_21_ARGU_ERROR;

    IIC_Start(&AHT21_IIC_Bus);
    IIC_SendByte(&AHT21_IIC_Bus, AHT21_CMD_READ_STATUS);
    if(IICWaitAck(&AHT21_IIC_Bus) != IIC_SUCCESS) 
    {
        return AHT_21_CONNECT_ERROR;
    }
    *status = IIC_ReceiveByte(&AHT21_IIC_Bus);
    IIC_SendNACK(&AHT21_IIC_Bus);
    IIC_Stop(&AHT21_IIC_Bus);
    return AHT_21_SUCCESS;
}

AHT21_Status_t AHT_Init(void)
{
    uint8_t cnt = 5;
    uint8_t status = 0;
	IIC_Init(&AHT21_IIC_Bus);
    if(xTaskGetSchedulerState() == taskSCHEDULER_NOT_STARTED) HAL_Delay(AHT21_T_POWERON_MS);
    else AHT21_DELAY_MS(AHT21_T_POWERON_MS);

    if(IIC_Mutex != NULL) IIC_Mutex_Lock();
    else return AHT_21_ARGU_ERROR;

	do
	{
        if(AHT_Read_Status(&status) != AHT_21_SUCCESS) 
        {
            IIC_Mutex_Unlock();     
            return AHT_21_CONNECT_ERROR;
        }
		if((status & AHT21_STATUS_CALIB_MASK) != AHT21_STATUS_CALIB_OK)
        {
            IIC_Start(&AHT21_IIC_Bus);
            IIC_SendByte(&AHT21_IIC_Bus, AHT21_ADDR_W);
            if(IICWaitAck(&AHT21_IIC_Bus) != IIC_SUCCESS) 
            {
                IIC_Mutex_Unlock();     
                return AHT_21_CONNECT_ERROR;
            }
            IIC_SendByte(&AHT21_IIC_Bus, AHT21_CMD_INIT);
            if(IICWaitAck(&AHT21_IIC_Bus) != IIC_SUCCESS) 
            {
                IIC_Mutex_Unlock();     
                return AHT_21_CONNECT_ERROR;
            }
            IIC_SendByte(&AHT21_IIC_Bus, AHT21_INIT_ARG1);
            if(IICWaitAck(&AHT21_IIC_Bus) != IIC_SUCCESS) 
            {
                IIC_Mutex_Unlock();     
                return AHT_21_CONNECT_ERROR;
            }
            IIC_SendByte(&AHT21_IIC_Bus, AHT21_INIT_ARG2);
            if(IICWaitAck(&AHT21_IIC_Bus) != IIC_SUCCESS) 
            {
                IIC_Mutex_Unlock();     
                return AHT_21_CONNECT_ERROR;
            }
            IIC_Stop(&AHT21_IIC_Bus);
            if(xTaskGetSchedulerState() == taskSCHEDULER_NOT_STARTED) AHT21_DELAY_MS(AHT21_T_POWERON_MS);
            else HAL_Delay(AHT21_T_POWERON_MS);
        }
        else
        {
            break;
        }

	}while(--cnt); 
    IIC_Mutex_Unlock();     
    if(!cnt)
    {
        return AHT_21_TIMEOUT_ERROR;
    }
	return AHT_21_SUCCESS;
}	

AHT21_Status_t AHT_Reset(void)
{
    if(IIC_Mutex != NULL) IIC_Mutex_Lock();
    else return AHT_21_ARGU_ERROR;
	IIC_Start(&AHT21_IIC_Bus);
	IIC_SendByte(&AHT21_IIC_Bus, AHT21_ADDR_W);
	if(IICWaitAck(&AHT21_IIC_Bus) != IIC_SUCCESS) 
    {
        IIC_Mutex_Unlock();     
        return AHT_21_CONNECT_ERROR;
    }
	IIC_SendByte(&AHT21_IIC_Bus, AHT21_CMD_SOFT_RESET);
	if(IICWaitAck(&AHT21_IIC_Bus) != IIC_SUCCESS) 
    {
        IIC_Mutex_Unlock();     
        return AHT_21_CONNECT_ERROR;
    }
    IIC_Stop(&AHT21_IIC_Bus);
    IIC_Mutex_Unlock();     
    return AHT_21_SUCCESS;
}

AHT21_Status_t AHT_Is_Cal(void)  
{
	uint8_t val = 0;
    
    if(AHT_Read_Status(&val) != AHT_21_SUCCESS) return AHT_21_CONNECT_ERROR;

    if((val & AHT21_STATUS_CALIB_MASK) == AHT21_STATUS_CALIB_OK)  //check NOR mode 
        return AHT_21_CALIBRATED;
    else  
        return AHT_21_CALIB_ERROR;
}

AHT21_Status_t AHT_Read(float *humi, float *temp)
{
    uint8_t data[6] = {0};
    uint32_t tpm;

    if(!humi && !temp) return AHT_21_ARGU_ERROR;
    if(IIC_Mutex != NULL) IIC_Mutex_Lock();
    else return AHT_21_ARGU_ERROR;

    if(AHT_Is_Cal() == AHT_21_CALIBRATED)
    {
        IIC_Start(&AHT21_IIC_Bus);
        IIC_SendByte(&AHT21_IIC_Bus, AHT21_ADDR_W);
        if(IICWaitAck(&AHT21_IIC_Bus) != IIC_SUCCESS) 
        {
            IIC_Mutex_Unlock();     
            return AHT_21_CONNECT_ERROR;
        }
        IIC_SendByte(&AHT21_IIC_Bus, AHT21_CMD_MEASURE);
        if(IICWaitAck(&AHT21_IIC_Bus) != IIC_SUCCESS) 
        {
            IIC_Mutex_Unlock();     
            return AHT_21_CONNECT_ERROR;
        }
        IIC_SendByte(&AHT21_IIC_Bus, AHT21_CMD_MEASURE);
        if(IICWaitAck(&AHT21_IIC_Bus) != IIC_SUCCESS) 
        {
            IIC_Mutex_Unlock();     
            return AHT_21_CONNECT_ERROR;
        }
        IIC_SendByte(&AHT21_IIC_Bus, AHT21_MEASURE_ARG1);
        if(IICWaitAck(&AHT21_IIC_Bus) != IIC_SUCCESS) 
        {
            IIC_Mutex_Unlock();     
            return AHT_21_CONNECT_ERROR;
        }
        IIC_SendByte(&AHT21_IIC_Bus, AHT21_MEASURE_ARG2);
        if(IICWaitAck(&AHT21_IIC_Bus) != IIC_SUCCESS) 
        {
            IIC_Mutex_Unlock();     
            return AHT_21_CONNECT_ERROR;
        }
        IIC_Stop(&AHT21_IIC_Bus);
        
        IIC_Mutex_Unlock();     
        AHT21_DELAY_MS(AHT21_T_MEASURE_WAIT_MS);
        IIC_Mutex_Lock();

        IIC_Start(&AHT21_IIC_Bus);
        IIC_SendByte(&AHT21_IIC_Bus, AHT21_ADDR_R);
        if(IICWaitAck(&AHT21_IIC_Bus) != IIC_SUCCESS) 
        {
            IIC_Mutex_Unlock();     
            return AHT_21_CONNECT_ERROR;
        }
        for(uint8_t i = 0; i < 6; i++)
        {
            data[i] = IIC_ReceiveByte(&AHT21_IIC_Bus);
            if(i == 5)
            {
                IIC_SendNACK(&AHT21_IIC_Bus);
            }
            else
            {
                IIC_SendACK(&AHT21_IIC_Bus); //最后一个字节发送NACK
            }
        }
        IIC_Stop(&AHT21_IIC_Bus);
        IIC_Mutex_Unlock();   
        tpm = AHT21_SRH_FROM(data);
        if(humi != NULL) *humi = AHT21_RH_FROM_RAW(tpm);

        tpm = AHT21_ST_FROM(data);
        if(temp != NULL) *temp = AHT21_T_FROM_RAW(tpm);
        
        return AHT_21_SUCCESS;
    }
    else
    {
        IIC_Mutex_Unlock();     
        return AHT_21_CALIB_ERROR;
    }

}



