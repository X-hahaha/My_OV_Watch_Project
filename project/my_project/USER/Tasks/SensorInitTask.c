#include "FreeRTOS.h"
#include "task.h"
#include "HWDataAccess.h"
#include "SensorInitTask.h"
#include "PageManager.h"
extern TaskHandle_t ChargCheckTask_handle;
void SensorInitTask(void *parameters)
{
    uint32_t NotificationValue = 0;

    //初始化传感器
    while(1)
    {
        if(xTaskNotifyWait(0, SENSOR_INIT_ALL, &NotificationValue, portMAX_DELAY) == pdPASS)
        {
            if(NotificationValue & SENSOR_INIT_REALTIME)
            {
                g_HW_Interface.RealTimeClock.Init();//初始化实时时钟
            }
            if(NotificationValue & SENSOR_INIT_POWER)
            {
                g_HW_Interface.Power.Init();//初始化电源
                if(g_HW_Interface.Power.IsCharging())
                {
                    xTaskNotify(ChargCheckTask_handle, 1, eSetBits);
                }
            }
            if(NotificationValue & SENSOR_INIT_BLE)
            {
                g_HW_Interface.BLE.Init();//初始化BLE
                g_HW_Interface.BLE.Enable();//使能BLE

            }
            if(NotificationValue & SENSOR_INIT_IMU)
            {
                if(!g_HW_Interface.IMU.Init())//初始化惯性测量单元
                {
                    g_HW_Interface.IMU.ConnectionError = 0;
                }
            }
            if(NotificationValue & SENSOR_INIT_AHT)
            {
                if(!g_HW_Interface.AHT21.Init())//初始化AHT21   
                {
                    g_HW_Interface.AHT21.ConnectionError = 0;
                }
            }
            if(NotificationValue & SENSOR_INIT_BAROMETER)
            {
                if(!g_HW_Interface.Barometer.Init())//初始化气压计  
                {
                    g_HW_Interface.Barometer.ConnectionError = 0;
                }
            }
            if(NotificationValue & SENSOR_INIT_ECOMPASS)
            {
                if(!g_HW_Interface.Ecompass.Init())//初始化电子指南针
                {
                    g_HW_Interface.Ecompass.ConnectionError = 0;
                }
            }
            if(NotificationValue & SENSOR_INIT_HR_Meter)
            {
                if(!g_HW_Interface.HR_meter.Init())//初始化心率计
                {
                    g_HW_Interface.HR_meter.ConnectionError = 0;
                }
            }
            if(NotificationValue & SENSOR_INIT_EEPROM)
            {
                g_HW_Interface.EEPROM.Init();//初始化EEPROM
            }

        }
    }
}