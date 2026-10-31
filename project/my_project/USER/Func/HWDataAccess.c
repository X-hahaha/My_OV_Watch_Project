#include "HWDataAccess.h"

#define HW_RTC_CURRENT_CENTURY 21
HW_InterfaceTypeDef g_HW_Interface;

/*
 * @brief: 计算日期是星期几
 * @param: y: 年
 * @param: m: 月
 * @param: d: 日
 * @param: c: 世纪
 * @return: 星期几
*/
static uint8_t HW_RTC_Weekday_Calculate(uint8_t y,uint8_t m,uint8_t d,uint8_t c)
{
	int w;
	if (m == 1 || m == 2)
	{y--, m += 12;}
	w = y + y / 4 + c / 4  + 26*(m + 1)/10 + d - 1 - 2 * c;
	while(w<0)
		w+=7;
	w%=7;
	w=(w==0)?7:w;
	return w;
}

void HW_RTC_DataTimeGet(HW_DateTimeTypeDef *Time)
{
    RTC_DateTypeDef nowdate;
    RTC_TimeTypeDef nowtime;
    #if HW_USE_RTC
		HAL_RTC_GetTime(&hrtc, &nowtime, RTC_FORMAT_BIN);
		HAL_RTC_GetDate(&hrtc, &nowdate, RTC_FORMAT_BIN);
        Time->Year = nowdate.Year;
        Time->Month = nowdate.Month;
        Time->Date = nowdate.Date;
        Time->Hours = nowtime.Hours;
        Time->Minutes = nowtime.Minutes;
        Time->Seconds = nowtime.Seconds;
        Time->WeekDay = nowdate.WeekDay;
    #else
        Time->Year = 26;
        Time->Month = 10;
        Time->Date = 21;
        Time->Hours = 9;
        Time->Minutes = 23;
        Time->Seconds = 45;
        Time->WeekDay = 0;
    #endif
}

void HW_RTC_Set_Data(uint8_t year,uint8_t month,uint8_t date)
{
    RTC_DateTypeDef nowdate;
    nowdate.Year = year;
    nowdate.Month = month;
    nowdate.Date = date;
	nowdate.WeekDay = HW_RTC_Weekday_Calculate(year, month, date, HW_RTC_CURRENT_CENTURY);
    #if HW_USE_RTC
        HAL_RTC_SetDate(&hrtc, &nowdate, RTC_FORMAT_BIN); 
    #endif
}

void HW_RTC_Set_Time(uint8_t hours,uint8_t minutes,uint8_t seconds)
{
    RTC_TimeTypeDef nowtime;
    nowtime.Hours = hours;
    nowtime.Minutes = minutes;
    nowtime.Seconds = seconds;
    #if HW_USE_RTC
        HAL_RTC_SetTime(&hrtc, &nowtime, RTC_FORMAT_BIN);
    #endif
}



void HW_Power_Init(void)
{
	#if HW_USE_BAT
		Power_Init();
	#endif
}

void HW_Power_Shutdown(void)
{
	#if HW_USE_BAT
		Power_DisEnable();
	#endif
}

uint8_t HW_Power_GetPower(void)
{
	#if HW_USE_BAT
		return Power_GetPower();
	#endif
		return 0;
}

void HW_BLE_Init(void)
{
	#if HW_USE_BLE
		BLE_GPIO_Init();
	#endif
}

void HW_BLE_Enable(void)
{
	#if HW_USE_BLE
		BLE_Enable();
	#endif
}

void HW_BLE_Disable(void)
{
	#if HW_USE_BLE
		BLE_Disable();
	#endif
}

void HW_LCD_Set_Light(uint8_t dc)
{
	#if HW_USE_LCD
		LCD_Set_Light(dc);
	#endif
}


int8_t HW_MPU_Init(void)
{
	#if HW_USE_IMU
		return IMU_Init();
	#endif
	return -1;
}

void HW_MPU_Wrist_Enable(void)
{
	#if HW_USE_IMU
		g_HW_Interface.IMU.wrist_is_enabled = 1;
	#endif
}


void HW_MPU_Wrist_Disable(void)
{
	#if HW_USE_IMU
		g_HW_Interface.IMU.wrist_is_enabled = 0;
	#endif
}


uint8_t HW_MPU_Get_Steps(uint32_t *steps)
{
	#if HW_USE_IMU
		if(!g_HW_Interface.IMU.ConnectionError)
		{
			if(!IMU_Get_Steps(steps))
			{
				return 0;
			}
			else
			{
				return -1;
			}
		}
	#endif
		return -1;
}

int8_t HW_MPU_Set_Steps(uint32_t count)
{
	#if HW_USE_IMU
		if(!g_HW_Interface.IMU.ConnectionError)
			return IMU_Set_Steps(count);
	#endif
		return -1;
}

uint8_t HW_AHT21_Init(void)
{
	#if HW_USE_AHT21
		return AHT_Init();
	#endif
		return -1;
}

int8_t HW_AHT21_Get_Humi_Temp(float *humi, float *temp)
{
	#if HW_USE_AHT21
		//temp and humi messure
		if(!g_HW_Interface.AHT21.ConnectionError)
		{
			if(!AHT_Read(humi,temp))
			{
				return 0;
			}
			else
			{
				return -1;
			}
		}
	#endif
		return -1;
}

uint8_t HW_Barometer_Init(void)
{
	#if HW_USE_BAROMETER
		return Barometer_Init();
	#endif
		return -1;
}

uint8_t HW_Compass_Init(void)
{
	#if HW_USE_Compass
		return Compass_Init();
	#endif

	return -1;
}

uint8_t HW_Barometer_Sleep(void)
{
	#if HW_USE_BAROMETER
		return Barometer_Sleep();
	#endif
}

uint8_t HW_Barometer_Wakeup(void)
{
	#if HW_USE_BAROMETER
		return Barometer_Wakeup();
	#endif
}

uint8_t HW_Barometer_GetTemperature(float *temp)
{
	#if HW_USE_BAROMETER
		return Barometer_Temperature_Calculate(temp);
	#endif
		return -1;
}
uint8_t HW_Barometer_GetPressure(float *press)
{
	#if HW_USE_BAROMETER
		return Barometer_Pressure_Calculate(press);
	#endif
		return -1;
}

uint8_t HW_Barometer_GetAltitude(float *altitude)
{
	#if HW_USE_BAROMETER
		return Barometer_Altitude_Calculate(altitude);
	#endif
		return -1;
}



uint8_t HW_Compass_Sleep(void)
{
	#if HW_USE_Compass
		return Compass_Sleep();
	#endif
}

uint8_t HW_Compass_Wakeup(void)
{
	#if HW_USE_Compass
		return Compass_Wakeup();
	#endif
}

uint8_t HW_Compass_ReadTemp(int16_t *temp)
{
	#if HW_USE_Compass
		return Compass_Read_Temp(temp);
	#endif
}

uint8_t HW_Compass_GetEulerAngles(float *pitch, float *roll, float *yaw)
{
	#if HW_USE_Compass
		return Compass_Get_Euler_Angles(pitch, roll, yaw);
	#endif
}



uint8_t HW_HeartRate_Init(void)
{
	#if HW_USE_HeartRate
		return HeartRate_Init();
	#endif

	return -1;

}
uint8_t HW_HeartRate_Sleep(void)
{
	#if HW_USE_HeartRate
		return HeartRate_Disable();
	#endif
}

uint8_t HW_HeartRate_GetHeartRate(uint16_t *hr)
{
	#if HW_USE_HeartRate
		return HeartRate_Get_Value(hr);
	#endif
		return -1;
}



HW_InterfaceTypeDef g_HW_Interface= {
    .RealTimeClock = {
        .GetDateTime = HW_RTC_DataTimeGet,
        .SetDate = HW_RTC_Set_Data,
        .SetTime = HW_RTC_Set_Time,
        .CalculateWeekday = HW_RTC_Weekday_Calculate
    },
    .BLE = {
		.Init = HW_BLE_Init,
        .Enable = HW_BLE_Enable,
        .Disable = HW_BLE_Disable
    },
    .Power = {
		.power_remain = 0,
		.Init = HW_Power_Init,
        .Shutdown = HW_Power_Shutdown,
		.BatCalculate = Power_GetPower
    },
    .LCD = {
        .SetLight = HW_LCD_Set_Light
    },

	.IMU = {
		.ConnectionError = 1,
		.Steps = 0,
		.wrist_is_enabled = 0,
		.wrist_state = WRIST_UP,
		.Init = HW_MPU_Init,
        .WristEnable = HW_MPU_Wrist_Enable,
        .WristDisable = HW_MPU_Wrist_Disable,
        .GetSteps = HW_MPU_Get_Steps,
		.SetSteps = HW_MPU_Set_Steps
    },
	.AHT21 = {
		.ConnectionError = 1,
		.humidity = 67,
		.temperature = 26,
		.Init = HW_AHT21_Init,
		.GetHumiTemp = HW_AHT21_Get_Humi_Temp
	},
	.Barometer = {
		.ConnectionError = 1,
		.altitude = 19,
		.Init = HW_Barometer_Init,
		.Sleep = HW_Barometer_Sleep,
		.Wakeup = HW_Barometer_Wakeup,
		.GetTemperature = HW_Barometer_GetTemperature,
		.GetPressure = HW_Barometer_GetPressure,
		.GetAltitude = HW_Barometer_GetAltitude

	},
	.Ecompass = {
		.ConnectionError = 1,
		.direction = 45,
		.Init = HW_Compass_Init,
		.Sleep = HW_Compass_Sleep,
		.Wakeup = HW_Compass_Wakeup,
		.ReadTemp = HW_Compass_ReadTemp,
		.GetEulerAngles = HW_Compass_GetEulerAngles
	},
	.HR_meter = {
		.ConnectionError = 1,
		.HrRate = 0,
		.SPO2 = 99,
		.Init = HW_HeartRate_Init,
		.Sleep = HW_HeartRate_Sleep,
		.GetHeartRate = HW_HeartRate_GetHeartRate
	}
};





