#ifndef __PERIPH_RTC_H__
#define __PERIPH_RTC_H__
#include <stdint.h>


typedef struct
{
    uint8_t WeekDay;    /*!< Specifies the RTC Date WeekDay.
                            This parameter must be a number between Min_WeekDay = 1 and Max_WeekDay = 7 */

    uint8_t Month;      /*!< Specifies the RTC Date Month (in BCD format).
                            This parameter must be a number between Min_Month = 1 and Max_Month = 12 */

    uint8_t Date;       /*!< Specifies the RTC Date.
                            This parameter must be a number between Min_Data = 1 and Max_Data = 31 */

    uint8_t Year;       /*!< Specifies the RTC Date Year.
                            This parameter must be a number between Min_Year = 0 and Max_Year = 99 */

    uint8_t Hours;      /*!< Specifies the RTC Time Hour.
                            This parameter must be a number between Min_Hours = 0 and Max_Hours = 23 */

    uint8_t Minutes;    /*!< Specifies the RTC Time Minutes.
                            This parameter must be a number between Min_Minutes = 0 and Max_Minutes = 59 */

    uint8_t Seconds;    /*!< Specifies the RTC Time Seconds.
                            This parameter must be a number between Min_Seconds = 0 and Max_Seconds = 59 */

} RTC_DateTimeTypeDef;


void RTC_GetDateTime(RTC_DateTimeTypeDef *nowdatetime);
void RTC_SetDate(uint8_t year, uint8_t month, uint8_t date);
void RTC_SetTime(uint8_t hours, uint8_t minutes, uint8_t seconds);
void RTC_Init(void);
#endif
