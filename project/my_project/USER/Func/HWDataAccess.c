/**
  ******************************************************************************
  * @file    HWDataAccess.c
  * @brief   硬件数据访问层（硬件抽象封装层）
  *          对各外设 BSP 驱动做统一封装，通过全局接口表 g_HW_Interface
  *          向上层应用提供与具体硬件解耦的标准化访问接口。
  *
  *          返回值约定：状态类函数返回 0 表示成功，返回非 0 表示失败。
  *          各模块可通过 HW_USE_xxx 宏独立裁剪（定义见 HWDataAccess.h）：
  *          宏关闭时对应函数执行空实现，或返回失败/数据兜底值。
  ******************************************************************************
  */
#include "HWDataAccess.h"
#include "periph_rtc.h"
#include "touch.h"
#include "DataSave.h"
#include "lv_port_disp.h"
#include "lv_port_indev.h"


#define RealTimeClock_period_ms  250
#define Power_period_ms  		 1000
#define IMU_period_ms  			 500
#define AHT21_period_ms  		 2000
#define Barometer_period_ms      2000
#define Compass_period_ms  		 500
#define HR_meter_period_ms       20



/* 全局硬件接口表：集中持有各模块的数据缓存与函数指针，上层统一通过它访问硬件 */
HW_InterfaceTypeDef g_HW_Interface;

/* Home 页 CAL 按钮在 LVGL 任务置位的 IMU 校准请求标志，由 SensorTask 上下文的
   HW_IMU_CalibrationPoll 消费并清零；单字节 volatile，Cortex-M4 上单次访问原子 */
static volatile uint8_t s_imu_cal_request = 0U;
/**
  * @brief  初始化 RTC
  * @retval 0: 初始化成功
  */
uint8_t HW_RTC_Init(void)//初始化RTC
{
	#if HW_USE_RTC
		RTC_Init();
	#endif
	return 0;
}
/**
  * @brief  更新 RTC 日期时间，将底层 RTC 当前时间读取到接口缓存 nowdatetime
  * @note   HW_USE_RTC=0 时写入一组 mock 时间，用于无硬件环境下的调试；
  *         底层无状态返回，本函数恒返回成功
  * @retval 0: 更新成功
  */
uint8_t HW_RTC_DataTimeUpdata(void)//更新RTC时间
{
	HW_DateTimeTypeDef tmp;
    #if HW_USE_RTC
		RTC_GetDateTime((RTC_DateTimeTypeDef *)&tmp);
	#else
		tmp.Year = 26;
		tmp.Month = 10;
		tmp.Date = 21;
		tmp.Hours = 9;
		tmp.Minutes = 23;
		tmp.Seconds = 45;
		tmp.WeekDay = 0;
    #endif
	g_HW_Interface.RealTimeClock.nowdatetime = tmp;
	g_HW_Interface.RealTimeClock.ConnectionError = 0;
	return 0;
}

/**
  * @brief  获取 RTC 当前日期时间
  * @param  nowdatetime: 输出参数，指向存放日期时间的结构体
  * @note   HW_USE_RTC=0 时向输出结构体写入 mock 时间
  * @retval 无
  */
void HW_RTC_GetDateTime(HW_DateTimeTypeDef *nowdatetime)//获取RTC时间
{
    #if HW_USE_RTC
		RTC_GetDateTime((RTC_DateTimeTypeDef *)nowdatetime);
	#else
		nowdatetime->Date = 26;
		nowdatetime->Month = 10;
		nowdatetime->Year = 26;
		nowdatetime->WeekDay = 0;
		nowdatetime->Hours = 9;
		nowdatetime->Minutes = 23;
		nowdatetime->Seconds = 45;

    #endif
}

/**
  * @brief  设置 RTC 日期
  * @param  year:  年（0~99）
  * @param  month: 月（1~12，BCD 格式）
  * @param  date:  日（1~31）
  * @retval 无
  */
void HW_RTC_Set_Data(uint8_t year,uint8_t month,uint8_t date)//设置RTC日期
{

    #if HW_USE_RTC
        RTC_SetDate(year, month, date); 
		g_HW_Interface.RealTimeClock.nowdatetime.Year = year;
		g_HW_Interface.RealTimeClock.nowdatetime.Month = month;
		g_HW_Interface.RealTimeClock.nowdatetime.Date = date;
    #endif
}

/**
  * @brief  设置 RTC 时间
  * @param  hours:   时（0~23）
  * @param  minutes: 分（0~59）
  * @param  seconds: 秒（0~59）
  * @retval 无
  */
void HW_RTC_Set_Time(uint8_t hours,uint8_t minutes,uint8_t seconds)//设置RTC时间	
{
    #if HW_USE_RTC
        RTC_SetTime(hours, minutes, seconds);
		g_HW_Interface.RealTimeClock.nowdatetime.Hours = hours;
		g_HW_Interface.RealTimeClock.nowdatetime.Minutes = minutes;
		g_HW_Interface.RealTimeClock.nowdatetime.Seconds = seconds;
    #endif
}

/**
  * @brief  电源模块初始化
  * @retval 无
  */
uint8_t HW_Power_Init(void)
{
	#if HW_USE_BAT
		Power_Init();
	#endif
	return 0;
}

/**
  * @brief  系统关机（切断电源输出）
  * @retval 无
  */
void HW_Power_Shutdown(void)
{
	#if HW_USE_BAT
		Power_OFF();
	#endif
}

/**
  * @brief  系统开机（使能电源输出）
  * @retval 无
  */
void HW_Power_PowerOn(void)
{
	#if HW_USE_BAT
		Power_ON();
	#endif
}

/**
  * @brief  更新电源数据缓存：剩余电量与充电状态
  * @note   底层函数无状态返回，模块启用即视为成功
  * @retval 0: 更新成功；1: HW_USE_BAT=0 模块裁剪
  */
uint8_t HW_UpdataPowerValue(void)
{
	#if HW_USE_BAT
		uint8_t remain = Power_GetPower();
		uint8_t charging = Battery_IsCharging();
		g_HW_Interface.Power.Power_Remain = remain;
		g_HW_Interface.Power.Charging = charging;
		g_HW_Interface.Power.ConnectionError = 0;
		return 0;
	#else
		g_HW_Interface.Power.ConnectionError = 1;
		return 1;
	#endif
}

/**
  * @brief  获取当前剩余电量
  * @retval 电量百分比；HW_USE_BAT=0 时兜底返回 0
  */
uint8_t HW_Power_GetPowerValue(void)
{
	#if HW_USE_BAT	
		return Power_GetPower();	
	#endif
	return 0;
}

/**
  * @brief  获取当前充电状态
  * @retval 0: 未充电；1: 充电中
  */
uint8_t HW_Power_IsCharging(void)
{
	#if HW_USE_BAT	
		return Battery_IsCharging();	
	#endif
	return 0;
}


/**
  * @brief  蓝牙模块 GPIO 初始化
  * @retval 0: 初始化成功
  */
uint8_t HW_BLE_Init(void)
{
	#if HW_USE_BLE
		BLE_Init();
	#endif
	return 0;
}

/**
  * @brief  使能蓝牙模块
  * @retval 无
  */
void HW_BLE_Enable(void)
{
	#if HW_USE_BLE
		BLE_Enable();
	#endif
}

/**
  * @brief  失能蓝牙模块
  * @retval 无
  */
void HW_BLE_Disable(void)
{
	#if HW_USE_BLE
		BLE_Disable();
	#endif
}

/**
  * @brief  LCD 显示屏初始化
  * @retval 无
  */
void HW_LCD_Init(void)
{
	#if HW_USE_LCD
		LCD_Init();
		LCD_Set_Light(80);
		LCD_Open_Light();
		
	#endif
}

/**
  * @brief  设置 LCD 背光亮度
  * @param  dc: 背光占空比/亮度等级
  * @retval 无
  */
void HW_LCD_Set_Light(uint8_t dc)
{
	#if HW_USE_LCD
		LCD_Set_Light(dc);
	#endif
}

/**
  * @brief  关闭 LCD 背光
  * @retval 无
  */
void HW_LCD_Close_Light(void)
{
	#if HW_USE_LCD
		LCD_Close_Light();
	#endif
}

/**
  * @brief  LCD 进入睡眠模式
  * @retval 无
  */
void HW_LCD_SleepIn(void)
{
	#if HW_USE_LCD
		LCD_SleepIn();
	#endif	
}

/**
  * @brief  LCD 退出睡眠模式
  * @retval 无
  */
void HW_LCD_SleepOut(void)
{
	#if HW_USE_LCD
		LCD_SleepOut();
	#endif
}

/**
  * @brief  注册 LCD 刷新完成回调函数
  * @param  cb: 回调函数指针（无参无返回值）
  * @retval 无
  */
void HW_LCD_Set_Flush_Complete_Callback(Hw_LCD_CallbackFunc_t cb)
{
	#if HW_USE_LCD
		LCD_Set_Flush_Complete_Callback(cb);
	#endif
}

/**
  * @brief  触摸芯片初始化
  * @retval 0: 初始化成功；1: 初始化失败或 HW_USE_LCD=0
  */
uint8_t HW_LCD_Touch_Init(void)
{
	#if HW_USE_LCD
		return CST816T_Init();
	#endif
	return 1;
}

/**
  * @brief  获取触摸坐标
  * @param  x_pos: 输出参数，X 坐标
  * @param  y_pos: 输出参数，Y 坐标
  * @retval 无
  */
void HW_LCD_Touch_Get_XY_AXIS(uint16_t *x_pos, uint16_t *y_pos)
{
	#if HW_USE_LCD	
		CST816T_Get_XY_AXIS(x_pos, y_pos);
	#endif

}

/**
  * @brief  获取触摸手指数量
  * @retval 手指数量；HW_USE_LCD=0 时兜底返回 0
  */
uint8_t HW_LCD_Touch_Get_FingerNum(void)
{
	#if HW_USE_LCD	
		return CST816T_Get_FingerNum();
	#endif
	return 0;
}

/**
  * @brief  触摸芯片进入深度睡眠
  * @retval 无
  */
void HW_LCD_Touch_Sleep(void)
{
	#if HW_USE_LCD	
		CST816T_Sleep();
	#endif
}

/**
  * @brief  触摸芯片从深度睡眠唤醒
  * @retval 无
  */
void HW_LCD_Touch_Wakeup(void)
{
	#if HW_USE_LCD	
		CST816T_Wakeup();
	#endif
}

/**
  * @brief  IMU 惯性测量单元初始化
  * @retval 0: 初始化成功；1: 初始化失败或 HW_USE_IMU=0
  */
uint8_t HW_MPU_Init(void)
{
	#if HW_USE_IMU
		return IMU_Init();
	#endif
	return 1;
}


/**
  * @brief  获取计步数据
  * @param  steps: 输出参数，当前步数
  * @retval 0: 获取成功；1: 获取失败、模块未连接或 HW_USE_IMU=0
  */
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
				return 1;
			}
		}
	#endif
	return 1;
}

/**
  * @brief  设置/复位计步数据
  * @param  count: 待写入的步数值
  * @retval 0: 设置成功；1: 设置失败、模块未连接或 HW_USE_IMU=0
  */
uint8_t HW_MPU_Set_Steps(uint32_t count)
{
	#if HW_USE_IMU
		if(!g_HW_Interface.IMU.ConnectionError)
		{
			if(!IMU_Set_Steps(count))
			{
				g_HW_Interface.IMU.Steps = count;
				return 0;
			}
			else
			{
				return 1;
			}
		}
	#endif
	return 1;
}

/**
  * @brief  IMU 进入低功耗睡眠模式
  * @param  rate: 低功耗模式下的输出速率
  * @retval 无
  */
void HW_MPU_EnterLpSleepMode(uint16_t rate)
{
	#if HW_USE_IMU
		if(!g_HW_Interface.IMU.ConnectionError)
			IMU_EnterLpSleepMode(rate);
	#endif
}

/**
  * @brief  IMU 退出低功耗睡眠模式
  * @retval 无
  */
void HW_MPU_ExitLpSleepMode(void)
{
	#if HW_USE_IMU
		if(!g_HW_Interface.IMU.ConnectionError)
			IMU_ExitLpSleepMode();
	#endif
}

/**
  * @brief  获取俯仰角与横滚角
  * @param  pitch: 输出参数，俯仰角
  * @param  roll:  输出参数，横滚角
  * @retval 0: 获取成功；1: 获取失败、模块未连接或 HW_USE_IMU=0
  */
uint8_t HW_MPU_Get_Pitch_Roll(float *pitch, float *roll)
{
	#if HW_USE_IMU
		if(!g_HW_Interface.IMU.ConnectionError)
		{
			if(!IMU_Get_Pitch_Roll(pitch, roll))
			{
				return 0;
			}
			else
			{
				return 1;
			}
		}
	#endif
		return 1;
}

/**
  * @brief  判断手表是否处于水平佩戴状态
  * @retval 1(WRIST_UP): 手腕抬起/水平；0(WRIST_DOWN): 手腕朝下
  * @note   模块未连接或 HW_USE_IMU=0 时兜底返回 0
  */
uint8_t HW_MPU_Isorizontal(void)
{
	#if HW_USE_IMU
		if(!g_HW_Interface.IMU.ConnectionError)
			return IMU_isHorizontal();
	#endif
		return 0;
}

/**
  * @brief  获取三轴加速度数据
  * @param  A_x: 输出参数，X 轴加速度
  * @param  A_y: 输出参数，Y 轴加速度
  * @param  A_z: 输出参数，Z 轴加速度
  * @retval 0: 获取成功；1: 获取失败、模块未连接或 HW_USE_IMU=0
  */
uint8_t HW_MPU_GetAccel(int16_t *A_x, int16_t *A_y, int16_t *A_z)
{
	#if HW_USE_IMU
		if(!g_HW_Interface.IMU.ConnectionError)
		{
			if(!IMU_Get_Accelerometer(A_x, A_y, A_z))	
			{
				return 0;
			}
			else	
			{
				return 1;
			}
		}
	#endif
	return 1;
}

/**
  * @brief  更新 IMU 数据缓存：步数、加速度、俯仰角与横滚角
  * @note   先读取到临时变量，全部子项成功后才一次性提交缓存；
  *         任一子项指针为 NULL 或读取失败，则不更新任何缓存
  * @retval 0: 全部更新成功；1: 任一子项失败或 HW_USE_IMU=0
  */
uint8_t HW_MPU_Updata_data(void)
{
	#if HW_USE_IMU
		uint32_t steps;
		int16_t ax, ay, az;
		float pitch, roll;

		if (g_HW_Interface.IMU.GetSteps == NULL)
		{
			return 1;
		}
		if (g_HW_Interface.IMU.GetSteps(&steps) != 0)
		{
			return 1;
		}
		if (g_HW_Interface.IMU.Get_Accelerometer == NULL)
		{
			return 1;
		}
		if (g_HW_Interface.IMU.Get_Accelerometer(&ax, &ay, &az) != 0)
		{
			return 1;
		}
		if (g_HW_Interface.IMU.Calc_PitchRoll == NULL)
		{
			return 1;
		}
		if (g_HW_Interface.IMU.Calc_PitchRoll(ax, ay, az, &pitch, &roll) != 0)
		{
			return 1;
		}

		/* 全部子项成功，一次性提交缓存，保证数据一致性 */
		g_HW_Interface.IMU.Steps = steps;
		g_HW_Interface.IMU.Ax = ax;
		g_HW_Interface.IMU.Ay = ay;
		g_HW_Interface.IMU.Az = az;
		g_HW_Interface.IMU.pitch = pitch;
		g_HW_Interface.IMU.roll = roll;
		return 0;
	#else
		return 1;
	#endif
}

/**
  * @brief  由同一次加速度采样解算俯仰/横滚角（HW 层包装，挂载到 IMU.Calc_PitchRoll）
  * @param  ax/ay/az: 本次 Update 已读取成功的加速度值（补偿后口径，与提交缓存一致）
  * @param  pitch/roll: 输出姿态角，单位弧度
  * @retval 0 成功；1 空指针或 HW_USE_IMU=0
  * @note   纯计算、不产生 I2C 读取，供 HW_MPU_Updata_data 复用前面已读到的同一组 ax/ay/az，
  *         消除旧流程内 Get_Accelerometer 后又 Get_Pitch_Roll 导致的重复采样。
  */
uint8_t HW_MPU_CalcPitchRoll(int16_t ax, int16_t ay, int16_t az, float *pitch, float *roll)
{
	#if HW_USE_IMU
		if(pitch == NULL || roll == NULL)
		{
			return 1;
		}
		IMU_Calculate_Pitch_Roll(ax, ay, az, pitch, roll);
		return 0;
	#else
		(void)ax;
		(void)ay;
		(void)az;
		(void)pitch;
		(void)roll;
		return 1;
	#endif
}

/**
  * @brief  Home 页 CAL 按钮请求一次 IMU 单面水平 RAM 校准（运行在 LVGL 任务，非阻塞）
  * @retval 0 已受理（由 SensorTask 的 HW_IMU_CalibrationPoll 异步执行）；1 HW_USE_IMU=0 裁剪
  * @note   上一次校准仍在 BUSY 时重复点击直接返回 0 并忽略，不累积请求；校准值仅存 RAM。
  */
uint8_t HW_IMU_RequestCalibration(void)
{
	#if HW_USE_IMU
		if(g_HW_Interface.IMU.CalibStatus == HW_IMU_CAL_BUSY)
		{
			return 0;
		}
		s_imu_cal_request = 1U;
		return 0;
	#else
		return 1;
	#endif
}

/**
  * @brief  IMU 校准轮询：由 SensorDataUpdateTask 每周期调用，消费 CAL 请求并在本任务上下文阻塞采样
  * @note   无请求立即返回；有请求时清标志 → 置 BUSY → 调驱动单面水平校准 → 按结果写
  *         CalibStatus/CalibOffX/Y/Z，成功时顺带清 IMU.ConnectionError。阻塞约 0.5s，
  *         发生在传感器任务而非 LVGL 任务，不会卡死界面；姿态不满足时进入 BADPOSE 且不覆盖旧 offset。
  */
void HW_IMU_CalibrationPoll(void)
{
	#if HW_USE_IMU
		IMU_Status_t cal_ret;
		int32_t off_x = 0, off_y = 0, off_z = 0;

		if(s_imu_cal_request == 0U)
		{
			return;
		}

		s_imu_cal_request = 0U;
		g_HW_Interface.IMU.CalibStatus = HW_IMU_CAL_BUSY;

		cal_ret = IMU_Calibrate_Accel_Level(IMU_ACCEL_CAL_SAMPLES, &off_x, &off_y, &off_z);
		if(cal_ret == IMU_SUCCESS)
		{
			g_HW_Interface.IMU.CalibOffX = off_x;
			g_HW_Interface.IMU.CalibOffY = off_y;
			g_HW_Interface.IMU.CalibOffZ = off_z;
			g_HW_Interface.IMU.CalibStatus = HW_IMU_CAL_OK;
			g_HW_Interface.IMU.ConnectionError = 0;
		}
		else if(cal_ret == IMU_CAL_ORIENT_ERROR)
		{
			/* 姿态不满足（需印字面朝上、大致水平静止）：驱动未写入新 offset，保留旧值 */
			g_HW_Interface.IMU.CalibStatus = HW_IMU_CAL_BADPOSE;
		}
		else
		{
			/* 通信/采样失败：同样保留旧 offset */
			g_HW_Interface.IMU.CalibStatus = HW_IMU_CAL_FAIL;
		}
	#endif
}


/**
  * @brief  更新 AHT21 温湿度数据缓存
  * @note   先读取到临时变量，成功后才提交缓存；失败则不更新
  * @retval 0: 更新成功；1: 接口未挂载、读取失败或 HW_USE_AHT21=0
  */
uint8_t HW_AHT21_Updata_data(void)
{
	#if HW_USE_AHT21
		float humi, temp;

		if (g_HW_Interface.AHT21.GetHumiTemp == NULL)
		{
			return 1;
		}
		if (g_HW_Interface.AHT21.GetHumiTemp(&humi, &temp) != 0)
		{
			return 1;
		}
		g_HW_Interface.AHT21.humidity = humi;
		g_HW_Interface.AHT21.temperature = temp;
		return 0;
	#else
		return 1;
	#endif
}

uint8_t HW_AHT21_LaunchMeasure(void)
{
	#if HW_USE_AHT21

		return AHT_LaunchMeasure();
	#endif
		return 1;
}

uint8_t HW_AHT21_GetValue(float *humi, float *temp)
{
	#if HW_USE_AHT21
		return AHT_GetValue(humi, temp);
	#endif
		return 1;
}



/**
  * @brief  AHT21 温湿度传感器初始化
  * @retval 0: 初始化成功；1: 初始化失败或 HW_USE_AHT21=0
  */
uint8_t HW_AHT21_Init(void)
{
	#if HW_USE_AHT21
		return AHT_Init();
	#endif
	return 1;
}

/**
  * @brief  获取温湿度测量值
  * @param  humi: 输出参数，湿度（%RH）
  * @param  temp: 输出参数，温度（℃）
  * @retval 0: 获取成功；1: 获取失败、模块未连接或 HW_USE_AHT21=0
  */
uint8_t HW_AHT21_Get_Humi_Temp(float *humi, float *temp)
{
	#if HW_USE_AHT21
		//temp and humi messure
		if(!g_HW_Interface.AHT21.ConnectionError)
		{
			if(!AHT_Read_Tem_Hum(humi,temp))
			{
				return 0;
			}
			else
			{
				return 1;
			}
		}
	#endif
		return 1;
}

/**
  * @brief  气压计初始化
  * @retval 0: 初始化成功；1: 初始化失败或 HW_USE_BAROMETER=0
  */
uint8_t HW_Barometer_Init(void)
{
	#if HW_USE_BAROMETER
		return Barometer_Init();
	#endif
		return 1;
}

/**
  * @brief  气压计进入睡眠
  * @retval 0: 成功；1: 失败或 HW_USE_BAROMETER=0
  */
uint8_t HW_Barometer_Sleep(void)
{
	#if HW_USE_BAROMETER
		return Barometer_Sleep();
	#endif
	return 1;
}

/**
  * @brief  气压计唤醒
  * @retval 0: 成功；1: 失败或 HW_USE_BAROMETER=0
  */
uint8_t HW_Barometer_Wakeup(void)
{
	#if HW_USE_BAROMETER
		return Barometer_Wakeup();
	#endif
	return 1;
}

/**
  * @brief  获取气压计温度
  * @param  temp: 输出参数，温度（℃）
  * @retval 0: 成功；1: 失败或 HW_USE_BAROMETER=0
  */
uint8_t HW_Barometer_GetTemperature(float *temp)
{
	#if HW_USE_BAROMETER
		return Barometer_Temperature_Calculate(temp);
	#endif
		return 1;
}

/**
  * @brief  获取大气压力
  * @param  press: 输出参数，压力（Pa）
  * @retval 0: 成功；1: 失败或 HW_USE_BAROMETER=0
  */
uint8_t HW_Barometer_GetPressure(float *press)
{
	#if HW_USE_BAROMETER
		return Barometer_Pressure_Calculate(press);
	#endif
		return 1;
}

/**
  * @brief  获取海拔高度
  * @param  altitude: 输出参数，海拔（m）
  * @retval 0: 成功；1: 失败或 HW_USE_BAROMETER=0
  */
uint8_t HW_Barometer_GetAltitude(float *altitude)
{
	#if HW_USE_BAROMETER
		return Barometer_Altitude_Calculate(altitude);
	#endif
		return 1;
}

/**
  * @brief  更新气压计数据缓存：温度、压力、海拔
  * @note   先读取到临时变量，全部子项成功后才一次性提交缓存；
  *         任一子项指针为 NULL 或读取失败，则不更新任何缓存
  * @retval 0: 全部更新成功；1: 任一子项失败或 HW_USE_BAROMETER=0
  */
uint8_t HW_Barometer_Updata_data(void)
{
	#if HW_USE_BAROMETER
		float temp, press, altitude;

		if (g_HW_Interface.Barometer.GetTemperature == NULL)
		{
			return 1;
		}
		if (g_HW_Interface.Barometer.GetTemperature(&temp) != 0)
		{
			return 1;
		}
		if (g_HW_Interface.Barometer.GetPressure == NULL)
		{
			return 1;
		}
		if (g_HW_Interface.Barometer.GetPressure(&press) != 0)
		{
			return 1;
		}
		if (g_HW_Interface.Barometer.GetAltitude == NULL)
		{
			return 1;
		}
		if (g_HW_Interface.Barometer.GetAltitude(&altitude) != 0)
		{
			return 1;
		}

		/* 全部子项成功，一次性提交缓存，保证数据一致性 */
		g_HW_Interface.Barometer.temperature = temp;
		g_HW_Interface.Barometer.pressure = press;
		g_HW_Interface.Barometer.altitude = altitude;
		return 0;
	#else
		return 1;
	#endif
}

/**
  * @brief  电子罗盘初始化
  * @retval 0: 初始化成功；1: 初始化失败或 HW_USE_Compass=0
  */
uint8_t HW_Compass_Init(void)
{
	#if HW_USE_Compass
		return Compass_Init();
	#endif
	return 1;
}

/**
  * @brief  电子罗盘进入睡眠
  * @retval 0: 成功；1: 失败或 HW_USE_Compass=0
  */
uint8_t HW_Compass_Sleep(void)
{
	#if HW_USE_Compass
		return Compass_Sleep();
	#endif
	return 1;
}

/**
  * @brief  电子罗盘唤醒
  * @retval 0: 成功；1: 失败或 HW_USE_Compass=0
  */
uint8_t HW_Compass_Wakeup(void)
{
	#if HW_USE_Compass
		return Compass_Wakeup();
	#endif
	return 1;
}

/**
  * @brief  读取罗盘温度
  * @param  temp: 输出参数，温度
  * @retval 0: 成功；1: 失败或 HW_USE_Compass=0
  */
uint8_t HW_Compass_ReadTemp(int16_t *temp)
{
	#if HW_USE_Compass
		return Compass_Read_Temp(temp);
	#endif
	return 1;
}

/**
  * @brief  获取欧拉角（俯仰、横滚、航向）
  * @param  pitch: 输出参数，俯仰角
  * @param  roll:  输出参数，横滚角
  * @param  yaw:   输出参数，航向角
  * @retval 0: 成功；1: 失败或 HW_USE_Compass=0
  */
uint8_t HW_Compass_GetEulerAngles(float *pitch, float *roll, float *yaw)
{
	#if HW_USE_Compass
		return Compass_Get_Euler_Angles(pitch, roll, yaw);
	#endif
	return 1;
}

/**
  * @brief  读取电子罗盘内置加速度三轴原始值（HW 包装，挂载到 Ecompass.Get_Accelerometer）
  * @param  A_x/A_y/A_z: 输出三轴原始值（LSM303 加速度计 ±4g 档，约 8192 LSB/g，小端）
  * @retval 0 成功；1 空指针、驱动读取失败或 HW_USE_Compass=0
  */
uint8_t HW_Compass_GetAccel(int16_t *A_x, int16_t *A_y, int16_t *A_z)
{
	#if HW_USE_Compass
		if(A_x == NULL || A_y == NULL || A_z == NULL)
		{
			return 1;
		}
		if(Compass_Get_Accelerometer(A_x, A_y, A_z) == COMPASS_SUCCESS)
		{
			return 0;
		}
		return 1;
	#else
		(void)A_x;
		(void)A_y;
		(void)A_z;
		return 1;
	#endif
}

/**
  * @brief  计算指南针的欧拉角（俯仰、横滚、航向）
  * @param  A_x/A_y/A_z: 输入三轴加速度值（LSM303 加速度计 ±4g 档，约 8192 LSB/g，小端）
  * @retval 0 成功；1 空指针、驱动读取失败或 HW_USE_Compass=0
  */
uint8_t HW_Compass_CalcEulerAngles(int16_t A_x, int16_t A_y, int16_t A_z, float *pitch, float *roll, float *yaw)
{
	#if HW_USE_Compass
		if(pitch == NULL || roll == NULL || yaw == NULL) return 1;
		Compass_Calculate_Pitch_Roll(A_x, A_y, A_z, pitch, roll);
		*yaw = Compass_Calculate_Yaw(A_x, A_y, A_z, *pitch, *roll);
		return 0;
	#endif
	return 1;
}

/**
  * @brief  更新电子罗盘数据缓存：欧拉角与温度
  * @note   先读取到临时变量，全部子项成功后才一次性提交缓存；
  *         任一子项指针为 NULL 或读取失败，则不更新任何缓存
  * @retval 0: 全部更新成功；1: 任一子项失败或 HW_USE_Compass=0
  */
uint8_t HW_Compass_Updata_data(void)
{
	#if HW_USE_Compass
		float pitch, roll, yaw;
		int16_t temp;
		int16_t cacc_x, cacc_y, cacc_z;

		if (g_HW_Interface.Ecompass.GetEulerAngles == NULL)
		{
			return 1;
		}

		if (g_HW_Interface.Ecompass.Get_Accelerometer == NULL)
		{
			return 1;
		}
		if (g_HW_Interface.Ecompass.Get_Accelerometer(&cacc_x, &cacc_y, &cacc_z) != 0)
		{
			return 1;
		}
		if(g_HW_Interface.Ecompass.Calc_EulerAngles == NULL)
		{
			return 1;
		}
		if(g_HW_Interface.Ecompass.Calc_EulerAngles(cacc_x, cacc_y, cacc_z, &pitch, &roll, &yaw) != 0)
		{
			return 1;
		}
		if (g_HW_Interface.Ecompass.ReadTemp == NULL)
		{
			return 1;
		}
		if (g_HW_Interface.Ecompass.ReadTemp(&temp) != 0)
		{
			return 1;
		}

		/* 全部子项成功，一次性提交缓存，保证数据一致性 */
		g_HW_Interface.Ecompass.pitch = pitch;
		g_HW_Interface.Ecompass.roll = roll;
		g_HW_Interface.Ecompass.yaw = yaw;
		g_HW_Interface.Ecompass.Temp = temp;
		g_HW_Interface.Ecompass.AccX = cacc_x;
		g_HW_Interface.Ecompass.AccY = cacc_y;
		g_HW_Interface.Ecompass.AccZ = cacc_z;
		return 0;
	#else
		return 1;
	#endif
}

/**
  * @brief  心率传感器初始化
  * @retval 0: 初始化成功；1: 初始化失败或 HW_USE_HeartRate=0
  */
uint8_t HW_HeartRate_Init(void)
{
	#if HW_USE_HeartRate
		return HeartRate_Init();
	#endif

	return 1;

}

/**
  * @brief  心率传感器失能（进入睡眠）
  * @retval 0: 成功；1: 失败或 HW_USE_HeartRate=0
  */
uint8_t HW_HeartRate_Sleep(void)
{
	#if HW_USE_HeartRate
		return HeartRate_Disable();
	#endif
	return 1;
}

/**
  * @brief  心率传感器使能（唤醒）
  * @retval 0: 成功；1: 失败或 HW_USE_HeartRate=0
  */
uint8_t HW_HeartRate_Wakeup(void)
{
	#if HW_USE_HeartRate
		return HeartRate_Enable();
	#endif
	return 1;
}


/**
  * @brief  获取心率值
  * @param  hr: 输出参数，心率（次/分）
  * @retval 0: 成功；1: 失败或 HW_USE_HeartRate=0
  */
uint8_t HW_HeartRate_GetHeartRate(uint16_t *hr)
{
	#if HW_USE_HeartRate
		return HeartRate_Get_Value(hr);
	#endif
		return 1;
}

/**
  * @brief  获取心率原始 ADC 采样值
  * @param  raw: 输出参数，原始采样值
  * @retval 0: 成功；1: 失败或 HW_USE_HeartRate=0
  */
uint8_t HW_HeartRate_GetRawValue(uint16_t *raw)
{
	#if HW_USE_HeartRate
		return HeartRate_Get_Value(raw);
	#endif
	return 1;
}

/**
  * @brief  更新心率数据缓存：原始采样值
  * @note   先读取到临时变量，成功后才提交缓存；失败则不更新
  * @retval 0: 更新成功；1: 接口未挂载、读取失败或 HW_USE_HeartRate=0
  */
uint8_t HW_HeartRate_Updata_data(void)
{
	#if HW_USE_HeartRate
		uint16_t raw;

		if (g_HW_Interface.HR_meter.GetRawValue == NULL)
		{
			return 1;
		}
		if (g_HW_Interface.HR_meter.GetRawValue(&raw) != 0)
		{
			return 1;
		}
		g_HW_Interface.HR_meter.RawValue = raw;
		return 0;
	#else
		return 1;
	#endif
}





/**
  * @brief  EEPROM 存储器初始化
  * @retval 0: 初始化成功；1: HW_USE_EEPROM=0 模块裁剪
  */
uint8_t HW_EEPROM_Init(void)
{
	#if HW_USE_EEPROM
		EEPROM_Init();
		return 0;
	#else
		return 1;
	#endif
}

/**
  * @brief  EEPROM 自检：校验首地址校验字
  * @retval 0: 校验通过；1: 校验失败或 HW_USE_EEPROM=0
  */
uint8_t HW_EEPROM_Check(void)
{
	#if HW_USE_EEPROM
		if (EEPROM_Check() == EEPROM_CHECK_OK)
		{
			return 0;
		}
		return 1;
	#else
		return 1;
	#endif
}

/**
  * @brief  从 EEPROM 指定地址读取数据
  * @param  buf:  输出缓冲区，存放读回的数据
  * @param  addr: 起始地址
  * @param  len:  读取长度（字节）
  * @retval 0: 读取成功；1: 读取失败或 HW_USE_EEPROM=0
  */
uint8_t HW_EEPROM_Read(uint8_t *buf, uint8_t addr, uint16_t len)
{
	#if HW_USE_EEPROM
		if (SettingGet(buf, addr, (uint8_t)len) == EEPROM_GET_SUCCESS)
		{
			return 0;
		}
		return 1;
	#else
		(void)buf;
		(void)addr;
		(void)len;
		return 1;
	#endif
}

/**
  * @brief  向 EEPROM 指定地址写入数据
  * @param  buf:  数据缓冲区
  * @param  addr: 起始地址
  * @param  len:  写入长度（字节）
  * @retval 0: 写入成功；1: 写入失败或 HW_USE_EEPROM=0
  */
uint8_t HW_EEPROM_Write(uint8_t *buf, uint8_t addr, uint16_t len)
{
	#if HW_USE_EEPROM
		if (SettingSave(buf, addr, (uint8_t)len) == EEPROM_SAVE_SUCCESS)
		{
			return 0;
		}
		return 1;
	#else
		(void)buf;
		(void)addr;
		(void)len;
		return 1;
	#endif
}

/* 全局硬件接口表初始化：挂载各模块封装函数；未实现的接口显式置 NULL，调用前必须判空 */
HW_InterfaceTypeDef g_HW_Interface= {
    /* RTC 实时时钟模块 */
    .RealTimeClock = {
		.Init = HW_RTC_Init,
		.nowdatetime = {0},
		.ConnectionError = 0,
        .Update_data = HW_RTC_DataTimeUpdata,	
		.GetDateTime = HW_RTC_GetDateTime,
        .SetDate = HW_RTC_Set_Data,
        .SetTime = HW_RTC_Set_Time
    },
    /* 蓝牙模块 */
    .BLE = {
		.Init = HW_BLE_Init,
        .Enable = HW_BLE_Enable,
        .Disable = HW_BLE_Disable
    },
    /* 电源管理模块 */
    .Power = {
		.Power_Remain = 0,
		.Charging = 0,
		.ConnectionError = 0,
		.Update_data = HW_UpdataPowerValue,
		.GetPowerValue = HW_Power_GetPowerValue,
		.IsCharging = HW_Power_IsCharging,
		.Init = HW_Power_Init,
        .PowerOff = HW_Power_Shutdown,
		.PowerOn = HW_Power_PowerOn,
    },
    /* LCD 显示与触摸模块 */
    .LCD = {
        .LCD_SetLight = HW_LCD_Set_Light,
        .LCD_CloseLight = HW_LCD_Close_Light,
		.LCD_Init = HW_LCD_Init,
		.LCD_Set_Flush_Complete_Callback = HW_LCD_Set_Flush_Complete_Callback,
		.LCD_SleepIn = HW_LCD_SleepIn,
		.LCD_SleepOut = HW_LCD_SleepOut,
		.touch_Get_FingerNum = HW_LCD_Touch_Get_FingerNum,
		.touch_Get_XY_AXIS = HW_LCD_Touch_Get_XY_AXIS,
		.touch_Init = HW_LCD_Touch_Init,
		.touch_Sleep = HW_LCD_Touch_Sleep,
		.touch_Wakeup = HW_LCD_Touch_Wakeup
    },

	/* IMU 惯性测量单元模块 */
	.IMU = {
		.ConnectionError = 1,
		.Steps = 0,
		.Ax = 0,
		.Ay = 0,
		.Az = 0,
		.Gx = 0,
		.Gy = 0,
		.Gz = 0,
		.pitch = 0,
		.roll = 0,
		.yaw = 0,
		.CalibStatus = HW_IMU_CAL_IDLE,
		.CalibOffX = 0,
		.CalibOffY = 0,
		.CalibOffZ = 0,
		.Update_data = HW_MPU_Updata_data,
		
		.Init = HW_MPU_Init,
        .GetSteps = HW_MPU_Get_Steps,
		.SetSteps = HW_MPU_Set_Steps,
		.EnterLpSleepMode = HW_MPU_EnterLpSleepMode,
		.ExitLpSleepMode = HW_MPU_ExitLpSleepMode,
		.Get_Pitch_Roll = HW_MPU_Get_Pitch_Roll,
		.Calc_PitchRoll = HW_MPU_CalcPitchRoll,
		.IsHorizontal = HW_MPU_Isorizontal,
		.Get_Accelerometer = HW_MPU_GetAccel,
		.Get_Gyroscope = NULL	/* 陀螺仪读取驱动暂未实现，调用前必须判空 */
    },
	/* AHT21 温湿度模块 */
	.AHT21 = {
		.ConnectionError = 1,

		.humidity = 67,
		.temperature = 26,
		.Update_data = HW_AHT21_Updata_data,
		.Init = HW_AHT21_Init,
		.GetHumiTemp = HW_AHT21_Get_Humi_Temp,
		.LaunchMeasure = HW_AHT21_LaunchMeasure,
		.GetValue = HW_AHT21_GetValue
	},
	/* 气压计模块 */
	.Barometer = {
		.ConnectionError = 1,
		.altitude = 0,
		.temperature = 0,
		.pressure = 0,
		.Update_data = HW_Barometer_Updata_data,

		.Init = HW_Barometer_Init,
		.Sleep = HW_Barometer_Sleep,
		.Wakeup = HW_Barometer_Wakeup,
		.GetTemperature = HW_Barometer_GetTemperature,
		.GetPressure = HW_Barometer_GetPressure,
		.GetAltitude = HW_Barometer_GetAltitude
	},
	/* 电子罗盘模块 */
	.Ecompass = {
		.ConnectionError = 1,

		.pitch = 0,
		.roll = 0,
		.yaw = 0,
		.Temp = 0,
		.AccX = 0,
		.AccY = 0,
		.AccZ = 0,
		.Update_data = HW_Compass_Updata_data,
		
		.Init = HW_Compass_Init,
		.Sleep = HW_Compass_Sleep,
		.Wakeup = HW_Compass_Wakeup,
		.ReadTemp = HW_Compass_ReadTemp,
		.GetEulerAngles = HW_Compass_GetEulerAngles,
		.Calc_EulerAngles = HW_Compass_CalcEulerAngles,
		.Get_Accelerometer = HW_Compass_GetAccel
	},
	/* 心率传感器模块 */
	.HR_meter = {
		.ConnectionError = 1,
		
		.RawValue = 0,
		.HeartRate = 0,
		.Update_data = HW_HeartRate_Updata_data,
		
		.Init = HW_HeartRate_Init,
		.Sleep = HW_HeartRate_Sleep,
		.Wakeup = HW_HeartRate_Wakeup,
		.GetHeartRate = HW_HeartRate_GetHeartRate,
		.GetRawValue = HW_HeartRate_GetRawValue,
	},
	/* EEPROM 存储模块 */
	.EEPROM = {
		.ConnectionError = 0,

		.Init = HW_EEPROM_Init,
		.Check = HW_EEPROM_Check,
		.Read = HW_EEPROM_Read,
		.Write = HW_EEPROM_Write,
	}
};