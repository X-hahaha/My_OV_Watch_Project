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

IIC_Bus_t SENSOR_IIC_BUS = 
{
    .IIC_SCL_PIN = SENSOR_SCL_Pin,
    .IIC_SDA_PIN = SENSOR_SDA_Pin,
    .IIC_SCL_PORT = SENSOR_SCL_GPIO_Port,
    .IIC_SDA_PORT = SENSOR_SDA_GPIO_Port,
    .IIC_Mutex = NULL,
};


static AHT21_Status_t AHT21_WR_Cmd(uint8_t *cmd, uint8_t len)
{
    if(!cmd) return AHT_21_ARGU_ERROR;
    IIC_Mutex_Lock(&SENSOR_IIC_BUS);

    IIC_Start(&SENSOR_IIC_BUS);
    IIC_SendByte(&SENSOR_IIC_BUS, AHT21_ADDR_W);
    if(IICWaitAck(&SENSOR_IIC_BUS) != IIC_SUCCESS) 
    {
        IIC_Mutex_Unlock(&SENSOR_IIC_BUS);     
        return AHT_21_CONNECT_ERROR;
    }
    for(uint8_t i = 0; i < len; i++)
    {
        IIC_SendByte(&SENSOR_IIC_BUS, cmd[i]);
        if(IICWaitAck(&SENSOR_IIC_BUS) != IIC_SUCCESS) 
        {
            IIC_Mutex_Unlock(&SENSOR_IIC_BUS);     
            return AHT_21_CONNECT_ERROR;
        }
    }
    IIC_Stop(&SENSOR_IIC_BUS);
    IIC_Mutex_Unlock(&SENSOR_IIC_BUS);     
    return AHT_21_SUCCESS;
}
static AHT21_Status_t AHT21_Read(uint8_t *buf, uint8_t len)
{
    if(!buf) return AHT_21_ARGU_ERROR;
    IIC_Mutex_Lock(&SENSOR_IIC_BUS);
    
    IIC_Start(&SENSOR_IIC_BUS);
    IIC_SendByte(&SENSOR_IIC_BUS, AHT21_ADDR_R);
    if(IICWaitAck(&SENSOR_IIC_BUS) != IIC_SUCCESS) 
    {
        IIC_Mutex_Unlock(&SENSOR_IIC_BUS);     
        return AHT_21_CONNECT_ERROR;
    }
    for(uint8_t i = 0; i < len; i++)
    {
        buf[i] = IIC_ReceiveByte(&SENSOR_IIC_BUS);
        if(i == len - 1)
        {
            IIC_SendNACK(&SENSOR_IIC_BUS);//最后一个字节发送NACK
        }
        else
        {
            IIC_SendACK(&SENSOR_IIC_BUS); 
        }
    }
    IIC_Stop(&SENSOR_IIC_BUS);
    IIC_Mutex_Unlock(&SENSOR_IIC_BUS);     
    return AHT_21_SUCCESS;
}



AHT21_Status_t AHT_Read_Status(uint8_t *status)
{
    if(!status) return AHT_21_ARGU_ERROR;
    return AHT21_Read(status, 1);
}

AHT21_Status_t AHT_Init(void)
{
    uint8_t cnt = 5;
    uint8_t status = 0;
    uint8_t Init_Series[3] = {AHT21_CMD_INIT, AHT21_INIT_ARG1, AHT21_INIT_ARG2};

	IICBus_Port_Init(&SENSOR_IIC_BUS);
    if(xTaskGetSchedulerState() == taskSCHEDULER_NOT_STARTED) HAL_Delay(AHT21_T_POWERON_MS);
    else AHT21_DELAY_MS(AHT21_T_POWERON_MS);

	do
	{
        if(AHT_Read_Status(&status) != AHT_21_SUCCESS) 
        {
            return AHT_21_CONNECT_ERROR;
        }
		if((status & AHT21_STATUS_CALIB_MASK) != AHT21_STATUS_CALIB_OK)
        {
            AHT21_WR_Cmd(Init_Series, 3);
            if(xTaskGetSchedulerState() == taskSCHEDULER_NOT_STARTED) HAL_Delay(AHT21_T_POWERON_MS);
            else AHT21_DELAY_MS(AHT21_T_POWERON_MS);
        }
        else
        {
            break;
        }

	}while(--cnt); 
    if(!cnt)
    {
        return AHT_21_TIMEOUT_ERROR;
    }
	return AHT_21_SUCCESS;
}	

AHT21_Status_t AHT_Reset(void)
{
    uint8_t cmd = AHT21_CMD_SOFT_RESET;
    return AHT21_WR_Cmd(&cmd, 1);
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

AHT21_Status_t AHT_Read_Tem_Hum(float *humi, float *temp)
{
    uint8_t data[6] = {0};
    AHT21_Status_t ret;
    uint8_t cmd_series[3] = {AHT21_CMD_MEASURE, AHT21_MEASURE_ARG1, AHT21_MEASURE_ARG2,};
    uint32_t tpm;
    if(!humi && !temp) return AHT_21_ARGU_ERROR;

    if(AHT_Is_Cal() == AHT_21_CALIBRATED)
    {
        ret = AHT21_WR_Cmd(cmd_series, 3);
        if(ret != AHT_21_SUCCESS) return ret;
        AHT21_DELAY_MS(AHT21_T_MEASURE_WAIT_MS);
        ret = AHT21_Read(data, 6);
        if(ret != AHT_21_SUCCESS) return ret;
        tpm = AHT21_SRH_FROM(data);
        if(humi != NULL) *humi = AHT21_RH_FROM_RAW(tpm);
        tpm = AHT21_ST_FROM(data);
        if(temp != NULL) *temp = AHT21_T_FROM_RAW(tpm);
        return AHT_21_SUCCESS;
    }
    else
    {
        return AHT_21_CALIB_ERROR;
    }

}
AHT21_Status_t AHT_LaunchMeasure(void)
{
    
    uint8_t ret = 0;
    uint8_t cmd_series[3] = {AHT21_CMD_MEASURE, AHT21_MEASURE_ARG1, AHT21_MEASURE_ARG2,};
    if(AHT_Is_Cal() == AHT_21_CALIBRATED)
    {
        ret = AHT21_WR_Cmd(cmd_series, 3);
        if(ret != AHT_21_SUCCESS) return ret;
        return AHT_21_SUCCESS;
    }
    else
    {
        return AHT_21_CALIB_ERROR;
    }

}
AHT21_Status_t AHT_GetValue(float *humi, float *temp)
{
    uint8_t ret = 0;
    uint8_t data[6] = {0};
    uint32_t tpm;
    
    ret = AHT21_Read(data, 6);
    if(ret != AHT_21_SUCCESS) return ret;
    tpm = AHT21_SRH_FROM(data);
    if(humi != NULL) *humi = AHT21_RH_FROM_RAW(tpm);
    tpm = AHT21_ST_FROM(data);
    if(temp != NULL) *temp = AHT21_T_FROM_RAW(tpm);
    
    return AHT_21_SUCCESS;
}


