#ifndef __HW_DATA_ACCESS_H__
#define __HW_DATA_ACCESS_H__

#include "main.h"
#include "stdint.h"
#include "rtc.h"
#include "power.h"
#include "ble.h"
#include "lcd.h"
#include "IMU.h"
#include "AHT21.h"
#include "barometer.h"
#include "compass.h"
#include "HeartRate.h"

#define HW_USE_RTC 1
#define HW_USE_BAT 1
#define HW_USE_BLE 1
#define HW_USE_LCD 1
#define HW_USE_IMU 1
#define HW_USE_AHT21 1
#define HW_USE_BAROMETER 1
#define HW_USE_Compass 1
#define HW_USE_HeartRate 1
#define HW_USE_EEPROM 1


typedef LCD_CallbackFunc_t Hw_LCD_CallbackFunc_t;
/**
  * @brief  HW RTC DateTime structure definition
  */
typedef struct
{
    uint8_t WeekDay;    /*!< Specifies the RTC Date WeekDay.
                            This parameter can be a value of @ref RTC_WeekDay_Definitions */

    uint8_t Month;      /*!< Specifies the RTC Date Month (in BCD format).
                            This parameter can be a value of @ref RTC_Month_Date_Definitions */

    uint8_t Date;       /*!< Specifies the RTC Date.
                            This parameter must be a number between Min_Data = 1 and Max_Data = 31 */

    uint8_t Year;       /*!< Specifies the RTC Date Year.
                            This parameter must be a number between Min_Data = 0 and Max_Data = 99 */

    uint8_t Hours;      /*!< Specifies the RTC Time Hour.
                            This parameter must be a number between Min_Data = 0 and Max_Data = 12 if the RTC_HourFormat_12 is selected
                            This parameter must be a number between Min_Data = 0 and Max_Data = 23 if the RTC_HourFormat_24 is selected */

    uint8_t Minutes;    /*!< Specifies the RTC Time Minutes.
                            This parameter must be a number between Min_Data = 0 and Max_Data = 59 */

    uint8_t Seconds;    /*!< Specifies the RTC Time Seconds.
                            This parameter must be a number between Min_Data = 0 and Max_Data = 59 */

} HW_DateTimeTypeDef;


/**
  * @brief  HW RTC Interface definition
  */
typedef struct
{
  /*data*/
  HW_DateTimeTypeDef nowdatetime;
  uint8_t ConnectionError;   /*!< RTC 更新状态预留字段：当前更新函数无底层状态返回，恒置 0（含 mock 分支），暂无错误累加与重连逻辑 */
  uint8_t (*Update_data)(void);

  /*interface*/
    uint8_t (*Init)(void);
    void (*GetDateTime)(HW_DateTimeTypeDef *nowdatetime);
    void (*SetDate)(uint8_t year, uint8_t month, uint8_t date);
    void (*SetTime)(uint8_t hours, uint8_t minutes, uint8_t seconds);
} HW_RTC_InterfaceTypeDef;


/**
  * @brief  HW BLE Interface definition
  */
typedef struct
{
    uint8_t (*Init)(void);
    void (*Enable)(void);
    void (*Disable)(void);
} HW_BLE_InterfaceTypeDef;


/**
  * @brief  HW Power Interface definition
  */
typedef struct
{
    /*data*/
    uint8_t Power_Remain;
    uint8_t (*Update_data)(void);

    /*status*/
    uint8_t Charging;
    uint8_t ConnectionError;   /*!< 最近一次更新状态镜像：0=正常，1=HW_USE_BAT=0 裁剪（电源暂无错误累加逻辑） */
    /*interface*/
    uint8_t (*Init)(void);//初始化
    void (*PowerOn)(void);//开启电源
    void (*PowerOff)(void);//关闭电源
    uint8_t (*GetPowerValue)(void);
    uint8_t (*IsCharging)(void);

} HW_Power_InterfaceTypeDef;


/**
  * @brief  HW LCD Interface definition
  */
typedef struct
{
    void (*LCD_Init)(void);//lcd初始化接口
    void (*LCD_SetLight)(uint8_t dc);//设置背光亮度接口
    void (*LCD_CloseLight)(void);//关闭背光接口
    void (*LCD_SleepIn)(void);//进入睡眠模式
    void (*LCD_SleepOut)(void);//退出睡眠模式
    void (*LCD_Set_Flush_Complete_Callback)(Hw_LCD_CallbackFunc_t cb);//设置刷新完成回调函数
    uint8_t (*touch_Init)(void);//初始化触摸
    void (*touch_Get_XY_AXIS)(uint16_t *x_pos, uint16_t *y_pos);//获取触摸坐标
    uint8_t (*touch_Get_FingerNum)(void);//获取触摸手指数量
    void (*touch_Sleep)(void);//进入深度睡眠模式
    void (*touch_Wakeup)(void);//从深度睡眠模式唤醒

} HW_LCD_InterfaceTypeDef;


/**
  * @brief  HW IMU wrist state defines
  */
#define WRIST_UP 1
#define WRIST_DOWN 0

/* ===== IMU 加速度 RAM 校准状态（Home CAL 标签显示 + SensorTask 轮询状态机） ===== */
#define HW_IMU_CAL_IDLE      0U   /*!< 空闲，尚未发起校准 */
#define HW_IMU_CAL_BUSY      1U   /*!< 正在 SensorTask 上下文阻塞采样 */
#define HW_IMU_CAL_OK        2U   /*!< 最近一次校准成功，offset 已生效 */
#define HW_IMU_CAL_FAIL      3U   /*!< 采样/通信失败，未覆盖旧 offset */
#define HW_IMU_CAL_BADPOSE   4U   /*!< 姿态不满足（未水平正装），未覆盖旧 offset */

/**
  * @brief  HW IMU Interface definition
  */
typedef struct
{

    /*status*/
    uint8_t ConnectionError;
    uint8_t wrist_is_enabled;

    /*data*/
    uint32_t Steps;
    int16_t Ax;
    int16_t Ay;
    int16_t Az;
    int16_t Gx;
    int16_t Gy;
    int16_t Gz;
    float pitch;
    float roll;
    float yaw;
    uint8_t CalibStatus;      /*!< RAM 校准状态，取值 HW_IMU_CAL_xxx（Home 显示 + 轮询状态机） */
    int32_t CalibOffX;        /*!< 最近一次校准生效的 X 轴零偏(LSB，仅 RAM) */
    int32_t CalibOffY;        /*!< 最近一次校准生效的 Y 轴零偏(LSB，仅 RAM) */
    int32_t CalibOffZ;        /*!< 最近一次校准生效的 Z 轴零偏(LSB，仅 RAM) */
    uint8_t (*Update_data)(void);

    /*interface*/
    uint8_t (*Init)(void);
    uint8_t (*GetSteps)(uint32_t *steps);
    uint8_t (*SetSteps)(uint32_t count);
    void (*EnterLpSleepMode)(uint16_t rate);
    void (*ExitLpSleepMode)(void);
    uint8_t (*Get_Pitch_Roll)(float *pitch, float *roll);
    uint8_t (*Calc_PitchRoll)(int16_t ax, int16_t ay, int16_t az, float *pitch, float *roll); /*!< 用同一次加速度采样纯计算姿态，供 Update 复用，避免重复 I2C 读取 */
    uint8_t (*IsHorizontal)(void);
    uint8_t (*Get_Accelerometer)(int16_t *A_x,int16_t *A_y,int16_t *A_z);
    uint8_t (*Get_Gyroscope)(int16_t *G_x,int16_t *G_y,int16_t *G_z);

} HW_IMU_InterfaceTypeDef;


/**
  * @brief  HW AHT21 Interface definition
  */
typedef struct
{

  /*data*/
  float humidity;
  float temperature;
  uint8_t (*Update_data)(void);

  /*status*/  
  uint8_t ConnectionError;

  /*interface*/
  uint8_t (*Init)(void);
  uint8_t (*GetHumiTemp)(float *humi, float *temp);
  uint8_t (*LaunchMeasure)(void);
  uint8_t (*GetValue)(float *humi, float *temp);
} HW_AHT21_InterfaceTypeDef;


/**
  * @brief  HW SPL06-001 Barometer Interface definition
  */
typedef struct
{
  /*status*/  
  uint8_t ConnectionError;
  /*data*/
  float altitude;
  float pressure;
  float temperature;
  uint8_t (*Update_data)(void);

  /*interface*/
  uint8_t (*Init)(void);
  uint8_t (*Sleep)(void);
  uint8_t (*Wakeup)(void);
  uint8_t (*GetTemperature)(float *temp);
  uint8_t (*GetPressure)(float *press);
  uint8_t (*GetAltitude)(float *altitude);
} HW_Barometer_InterfaceTypeDef;

/**
  * @brief  HW LSM_303 E-compass Interface definition
  */
typedef struct
{

  /*status*/  
  uint8_t ConnectionError;

  /*data, unit: rad
                  dir *= 180.0f / PI;
                if(dir < 0) dir += 360;
                if(dir >= 0 && dir <= 360)
                {
                    g_HW_Interface.Ecompass.direction = (uint16_t)dir;
                }
            }
  */
  float pitch;
  float roll;
  float yaw;
  float Temp;
  int16_t AccX;   /*!< LSM303 内置加速度计 X 原始值（±4g，约 8192 LSB/g，小端），调试显示用 */
  int16_t AccY;   /*!< LSM303 内置加速度计 Y 原始值 */
  int16_t AccZ;   /*!< LSM303 内置加速度计 Z 原始值 */
  uint8_t (*Update_data)(void);

  /*interface*/
  uint8_t (*Init)(void);
  uint8_t (*Sleep)(void);
  uint8_t (*Wakeup)(void);
  uint8_t (*ReadTemp)(int16_t *temp);
  uint8_t (*GetEulerAngles)(float *pitch, float *roll, float *yaw);
  uint8_t (*Get_Accelerometer)(int16_t *A_x, int16_t *A_y, int16_t *A_z); /*!< 读取内置加速度三轴原始值，0 成功/1 失败 */
  uint8_t (*Calc_EulerAngles)(int16_t A_x, int16_t A_y, int16_t A_z, float *pitch, float *roll, float *yaw);

} HW_Ecompass_InterfaceTypeDef;

/**
  * @brief  HW EM7028 heart rate meter Interface definition
  */
typedef struct
{

  /*status*/  
  uint8_t ConnectionError;
  /*data*/
  uint16_t RawValue;
  uint16_t HeartRate;
  uint8_t (*Update_data)(void);
  /*interface*/
  uint8_t (*Init)(void);
  uint8_t (*Sleep)(void);
  uint8_t (*Wakeup)(void);
  uint8_t (*GetHeartRate)(uint16_t *hr);
  uint8_t (*GetRawValue)(uint16_t *raw);
} HW_HRmeter_InterfaceTypeDef;

typedef struct
{
  /*status*/  
  uint8_t ConnectionError;
  /*interface*/
  uint8_t (*Init)(void);
  uint8_t (*Check)(void);
  uint8_t (*Read)(uint8_t *buf, uint8_t addr, uint16_t len);
  uint8_t (*Write)(uint8_t *buf, uint8_t addr, uint16_t len);
  
}HW_EEPROM_InterfaceTypeDef;


/**
  * @brief  Hardware Interface structure definition
  */
typedef struct
{
    HW_RTC_InterfaceTypeDef RealTimeClock;
    HW_BLE_InterfaceTypeDef BLE;
    HW_Power_InterfaceTypeDef Power;
    HW_LCD_InterfaceTypeDef LCD;
    HW_IMU_InterfaceTypeDef IMU;
    HW_AHT21_InterfaceTypeDef AHT21;
    HW_Barometer_InterfaceTypeDef Barometer;
    HW_Ecompass_InterfaceTypeDef Ecompass;
    HW_HRmeter_InterfaceTypeDef HR_meter;
    HW_EEPROM_InterfaceTypeDef EEPROM;
} HW_InterfaceTypeDef;

extern HW_InterfaceTypeDef g_HW_Interface;

/* ============================================================================
 * 跨模块直接调用的 HW 普通函数原型（本头文件此前只暴露全局结构体，
 * 新增的服务函数在此统一声明，避免 C99 隐式声明导致的签名/返回值风险）
 * ==========================================================================*/

/* IMU 单面水平 RAM 校准：Home 按钮在 LVGL 任务里仅置请求标志（返回 0=已受理，1=裁剪）；
   真正的阻塞采样由 SensorTask 周期调用 HW_IMU_CalibrationPoll 在传感器任务上下文完成 */
uint8_t HW_IMU_RequestCalibration(void);
void    HW_IMU_CalibrationPoll(void);



#endif