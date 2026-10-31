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
    void (*GetDateTime)(HW_DateTimeTypeDef *nowdatetime);
    void (*SetDate)(uint8_t year, uint8_t month, uint8_t date);
    void (*SetTime)(uint8_t hours, uint8_t minutes, uint8_t seconds);
    uint8_t (*CalculateWeekday)(uint8_t year, uint8_t month, uint8_t date, uint8_t century);
} HW_RTC_InterfaceTypeDef;


/**
  * @brief  HW BLE Interface definition
  */
typedef struct
{
    void (*Init)(void);
    void (*Enable)(void);
    void (*Disable)(void);
} HW_BLE_InterfaceTypeDef;


/**
  * @brief  HW Power Interface definition
  */
typedef struct
{
    uint8_t power_remain;

    void (*Init)(void);
    void (*Shutdown)(void);
    uint8_t (*BatCalculate)(void);
} HW_Power_InterfaceTypeDef;


/**
  * @brief  HW LCD Interface definition
  */
typedef struct
{
    void (*SetLight)(uint8_t dc);
} HW_LCD_InterfaceTypeDef;


/**
  * @brief  HW IMU wrist state defines
  */
#define WRIST_UP 1
#define WRIST_DOWN 0

/**
  * @brief  HW IMU Interface definition
  */
typedef struct
{
    uint8_t ConnectionError;
    uint8_t wrist_state;
    uint8_t wrist_is_enabled;
    uint32_t Steps;

    int8_t (*Init)(void);
    void (*WristEnable)(void);
    void (*WristDisable)(void);
    uint8_t (*GetSteps)(uint32_t *steps);
    int8_t (*SetSteps)(unsigned long count);
} HW_IMU_InterfaceTypeDef;


/**
  * @brief  HW AHT21 Interface definition
  */
typedef struct
{
  uint8_t ConnectionError;
  float temperature;
  float humidity;
  uint8_t (*Init)(void);
  int8_t (*GetHumiTemp)(float *humi, float *temp);
} HW_AHT21_InterfaceTypeDef;


/**
  * @brief  HW SPL06-001 Barometer Interface definition
  */
typedef struct
{
  uint8_t ConnectionError;
  int16_t altitude;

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
  uint8_t ConnectionError;
  uint16_t direction;
  
  uint8_t (*Init)(void);
  uint8_t (*Sleep)(void);
  uint8_t (*Wakeup)(void);
  uint8_t (*ReadTemp)(int16_t *temp);
  uint8_t (*GetEulerAngles)(float *pitch, float *roll, float *yaw);

} HW_Ecompass_InterfaceTypeDef;

/**
  * @brief  HW EM7028 heart rate meter Interface definition
  */
typedef struct
{
  uint8_t ConnectionError;
  uint8_t HrRate;
  uint8_t SPO2;
  uint8_t (*Init)(void);
  uint8_t (*Sleep)(void);
  uint8_t (*GetHeartRate)(uint16_t *hr);
} HW_HRmeter_InterfaceTypeDef;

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
} HW_InterfaceTypeDef;

extern HW_InterfaceTypeDef g_HW_Interface;


#endif
