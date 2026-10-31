#include "FreeRTOS.h"
#include "task.h"
#include "HWDataAccess.h"
#include "Diag.h"
#include "RingBuf.h"
#include "HeartRate.h"

void HeartRateDataUpdataTask(void *parameters)
{

    TickType_t HR_last_retry = 0;
    uint8_t ret = 0;
    TickType_t lastWakeTime = xTaskGetTickCount();
    uint16_t tmp = 0;
    

    while(1)
    {
        if(g_HW_Interface.HR_meter.ConnectionError == 1)
        {
            if(xTaskGetTickCount() - HR_last_retry > pdMS_TO_TICKS(3000))
            {
                HR_last_retry = xTaskGetTickCount();
                ret = g_HW_Interface.HR_meter.Init();
                switch(ret)
                {
                    case HeartRate_SUCCESS:
                        g_HW_Interface.HR_meter.ConnectionError = 0;
                        LOG("HeartRate INIT SUCCESS");
                        break;
                    case HeartRate_CONNECT_ERROR:
                        g_HW_Interface.HR_meter.ConnectionError = 1;
                        LOG("HeartRate Connect Error");
                        break;
                    case HeartRate_INIT_ERROR:
                        g_HW_Interface.HR_meter.ConnectionError = 1;
                        LOG("HeartRate Init Error");
                        break;
                    default:
                        g_HW_Interface.HR_meter.ConnectionError = 1;
                        break;
                }
                ret = 0;
            }
        }
        else
        {
            if(g_HW_Interface.HR_meter.GetHeartRate(&tmp) != HeartRate_SUCCESS) 
            {
                g_HW_Interface.HR_meter.ConnectionError = 1;
            }
            else
            {
                float hr = HeartRateCalculate((float)tmp);
                if(hr != 0)
                {
                    g_HW_Interface.HR_meter.HrRate = (uint8_t)hr;
                }
            }
            
        }
        vTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(20));
    }
}


void SensorDataUpdateTask(void *parameters)
{
    float humi, temp, dir, alt;
    uint32_t steps;
    uint8_t ret = 0;

    if(g_HW_Interface.AHT21.GetHumiTemp == NULL || g_HW_Interface.AHT21.Init == NULL) FAIL(DIAG_FAIL_ARGU_ERROR);//检查AHT21接口是否为空指针
    if(g_HW_Interface.Barometer.GetAltitude == NULL || g_HW_Interface.Barometer.Init == NULL) FAIL(DIAG_FAIL_ARGU_ERROR);//检查Barometer接口是否为空指针
    if(g_HW_Interface.Ecompass.GetEulerAngles == NULL || g_HW_Interface.Ecompass.Init == NULL) FAIL(DIAG_FAIL_ARGU_ERROR);//检查Compass接口是否为空指针

    while(1)
    {
        //温湿度
        if(g_HW_Interface.AHT21.ConnectionError >= 5)
        {
            
            ret = g_HW_Interface.AHT21.Init();
            switch(ret)
            {
                case AHT_21_SUCCESS:
                    g_HW_Interface.AHT21.ConnectionError = 0;
                    LOG("AHT21 INIT SUCCESS");
                    break;
                case AHT_21_CONNECT_ERROR:
                    g_HW_Interface.AHT21.ConnectionError = 1;
                    LOG("AHT21 Connect Error");
                    break;
                case AHT_21_TIMEOUT_ERROR:
                    g_HW_Interface.AHT21.ConnectionError = 1;
                    LOG("AHT21 Timeout Error");
                    break;
                default:
                    g_HW_Interface.AHT21.ConnectionError = 1;
                    break;
            }
            ret = 0;
        }
        else
        {
            if(!g_HW_Interface.AHT21.GetHumiTemp(&humi, &temp))
            {
                g_HW_Interface.AHT21.ConnectionError = 0;  //防止NACK毛刺导致连接错误
                if(temp > -10 && temp < 50 && humi >= 0 && humi <= 100 )
                {
                    g_HW_Interface.AHT21.humidity = humi * 10; //×10方便后续截断小数位
                    g_HW_Interface.AHT21.temperature = temp * 10;
                }
            }
            else
            {
                g_HW_Interface.AHT21.ConnectionError += 1;
            }
        }
        //偏航角
        if(g_HW_Interface.Ecompass.ConnectionError >= 5)
        {
            ret = g_HW_Interface.Ecompass.Init();
            switch(ret)
            {
                case COMPASS_SUCCESS:
                    g_HW_Interface.Ecompass.ConnectionError = 0;
                    LOG("COMPASS INIT SUCCESS");
                    break;
                case COMPASS_CONNECT_ERROR:
                    g_HW_Interface.Ecompass.ConnectionError = 1;
                    LOG("COMPASS Connect Error");
                    break;
                case COMPASS_TIMEOUT_ERROR:
                    g_HW_Interface.Ecompass.ConnectionError = 1;
                    LOG("COMPASS Timeout Error");
                    break;
                default:
                    g_HW_Interface.Ecompass.ConnectionError = 1;
                    break;
            }
            ret = 0;
        }
        else
        {
            if(!g_HW_Interface.Ecompass.GetEulerAngles(NULL, NULL, &dir))
            {
                g_HW_Interface.Ecompass.ConnectionError = 0;  //防止NACK毛刺导致连接错误    
                dir *= 180.0f / PI;
                if(dir < 0) dir += 360;
                if(dir >= 0 && dir <= 360)
                {
                    g_HW_Interface.Ecompass.direction = (uint16_t)dir;
                }
            }
            else
            {
                g_HW_Interface.Ecompass.ConnectionError += 1;
            }
        }
        //海拔
        if(g_HW_Interface.Barometer.ConnectionError >= 5)
        {

            ret = g_HW_Interface.Barometer.Init();
            switch(ret)
            {
                case Barometer_SUCCESS:
                    g_HW_Interface.Barometer.ConnectionError = 0;
                    LOG("BAROMETER INIT SUCCESS");
                    break;
                case Barometer_CONNECT_ERROR:
                    g_HW_Interface.Barometer.ConnectionError = 1;
                    LOG("BAROMETER Connect Error");
                    break;
                case Barometer_INIT_ERROR:
                    g_HW_Interface.Barometer.ConnectionError = 1;
                    LOG("BAROMETER Init Error");
                    break;
                default:
                    g_HW_Interface.Barometer.ConnectionError = 1;
                    break;
            }
            ret = 0;
        }
        else
        {
            if(!g_HW_Interface.Barometer.GetAltitude(&alt))
            {
                g_HW_Interface.Barometer.ConnectionError = 0;  //防止NACK毛刺导致连接错误
                g_HW_Interface.Barometer.altitude = (int16_t)alt;
            }
            else
            {
                g_HW_Interface.Barometer.ConnectionError += 1;
            }
        }
        //步数
        if(g_HW_Interface.IMU.ConnectionError >= 5)
        {
            
            ret = g_HW_Interface.IMU.Init();
            switch(ret)
            {
                case IMU_SUCCESS:
                    g_HW_Interface.IMU.ConnectionError = 0;
                    LOG("IMU INIT SUCCESS");
                    break;
                case IMU_CONNECT_ERROR:
                    g_HW_Interface.IMU.ConnectionError = 1;
                    LOG("IMU Connect Error");
                    break;
                case IMU_INIT_ERROR:
                    g_HW_Interface.IMU.ConnectionError = 1;
                    LOG("IMU Init Error");
                    break;
                default:
                    g_HW_Interface.IMU.ConnectionError = 1;
                    break;
            }
            ret = 0;
        }
        else
        {
            if(!g_HW_Interface.IMU.GetSteps(&steps))
            {
                    g_HW_Interface.IMU.ConnectionError = 0;  //防止NACK毛刺导致连接错误
                    g_HW_Interface.IMU.Steps = steps;
            }
            else
            {
                g_HW_Interface.IMU.ConnectionError += 1;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}

