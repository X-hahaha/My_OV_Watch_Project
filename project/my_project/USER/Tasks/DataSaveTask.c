#include "DataSave.h"
#include "FreeRTOS.h"
#include "task.h"
#include "HWDataAccess.h"
#include "Diag.h"

uint8_t ui_APPSy_EN;

void DataSaveTask(void *parameter)
{
    uint8_t dat[5];
    BaseType_t ret = pdFAIL;
    uint32_t current_steps;
    HW_DateTimeTypeDef nowdatetime;

    /*开机恢复数据*/
    g_HW_Interface.RealTimeClock.GetDateTime(&nowdatetime);//获取当前系统时间
    if(g_HW_Interface.EEPROM.Read(dat, 0x20, 5)) FAIL(DIAG_FAIL_SERSOR_ERROR);//获取当前存储的数据，失败则停机诊断
    if(dat[0] != nowdatetime.Date)//不同天，重置EEPROM步数和IMU步数为0
    {
        if(!g_HW_Interface.IMU.ConnectionError)
        {
            g_HW_Interface.IMU.SetSteps(0);
        }
        uint8_t tem[5] = {0};
        tem[0]=nowdatetime.Date;
        g_HW_Interface.EEPROM.Write(tem, 0x20, 5);
    }
    else//同一天，更新EEPROM的步数，防止掉电丢失
    {
        current_steps = (uint32_t)dat[1] << 24 | dat[2] << 16 | dat[3] << 8 | dat[4];
        if(!g_HW_Interface.IMU.ConnectionError)
        {
            g_HW_Interface.IMU.SetSteps(current_steps);
        }
    }
	if(!g_HW_Interface.EEPROM.Read(dat, 0x10, 2))//获取IMU状态，读成功才恢复设置
    {
        if(dat[0] != g_HW_Interface.IMU.wrist_is_enabled) g_HW_Interface.IMU.wrist_is_enabled = dat[0];
        if(dat[1] != ui_APPSy_EN) ui_APPSy_EN = dat[1];
    }
    
    while(1)
	{

        ret = xTaskNotifyWait(UINT32_MAX, UINT32_MAX, NULL, pdMS_TO_TICKS(2000));//等待事件或超时唤醒
        if(ret == pdTRUE)//有设置事件触发
        {
            dat[0] = g_HW_Interface.IMU.wrist_is_enabled;
            dat[1] = ui_APPSy_EN;
            g_HW_Interface.EEPROM.Write(dat, 0x10, 2);//保存IMU状态
        }
        if(g_HW_Interface.EEPROM.Read(dat, 0x20, 5)) continue;//读失败跳过本轮
        if(dat[0] != g_HW_Interface.RealTimeClock.nowdatetime.Date)//不同天，重置EEPROM步数为0
        {
            if(!g_HW_Interface.IMU.ConnectionError)
                g_HW_Interface.IMU.SetSteps(0);

            dat[0] = g_HW_Interface.RealTimeClock.nowdatetime.Date;
            dat[4] = 0;
            dat[3] = 0;
            dat[2] = 0;
            dat[1] = 0;
            g_HW_Interface.EEPROM.Write(dat, 0x20, 5);
        }
        else//同一天，更新EEPROM的步数
        {
            current_steps = (uint32_t)dat[1] << 24 | dat[2] << 16 | dat[3] << 8 | dat[4];
            if(current_steps != g_HW_Interface.IMU.Steps)
            {
                uint32_t temp = g_HW_Interface.IMU.Steps;
                dat[4] = temp & 0xff;
                dat[3] = temp >> 8 & 0xff;
                dat[2] = temp >> 16 & 0xff;
                dat[1] = temp >> 24 & 0xff;
                g_HW_Interface.EEPROM.Write(&dat[1], 0x21, 4);
            }
        }
        
	}
}