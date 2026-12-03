#include "main.h"
#include "periph_rtc.h"
#include "rtc.h"

static uint8_t calc_week(int year, int month, int data)
{
    static const int t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};

    if (month < 1 || month > 12) {
        return UINT8_MAX; /* 错误 */
    }

    int yy = year - (month < 3);
    long long s = (long long)yy + yy / 4 - yy / 100 + yy / 400
                + t[month - 1] + data;

    int w = (int)(s % 7);
    if (w < 0) {
        w += 7;
    }

    return (uint8_t)w; /* 0=星期日 */
}

void RTC_GetDateTime(RTC_DateTimeTypeDef *nowdatetime)
{
    RTC_TimeTypeDef sTime;
    RTC_DateTypeDef sDate;
    HAL_RTC_GetTime(&hrtc, &sTime, RTC_FORMAT_BIN);
    HAL_RTC_GetDate(&hrtc, &sDate, RTC_FORMAT_BIN);
    nowdatetime->Hours = sTime.Hours;
    nowdatetime->Minutes = sTime.Minutes;
    nowdatetime->Seconds = sTime.Seconds;
    nowdatetime->Year = sDate.Year;
    nowdatetime->Month = sDate.Month;
    nowdatetime->Date = sDate.Date;
    nowdatetime->WeekDay = calc_week(sDate.Year, sDate.Month, sDate.Date);
}
void RTC_SetDate(uint8_t year, uint8_t month, uint8_t date)
{
    RTC_DateTypeDef nowdate;
    nowdate.Year = year;
    nowdate.Month = month;
    nowdate.Date = date;
	nowdate.WeekDay = calc_week(year, month, date);
    HAL_RTC_SetDate(&hrtc, &nowdate, RTC_FORMAT_BIN); 
}
void RTC_SetTime(uint8_t hours, uint8_t minutes, uint8_t seconds)
{
    RTC_TimeTypeDef nowtime;
    nowtime.Hours = hours;
    nowtime.Minutes = minutes;
    nowtime.Seconds = seconds;
    HAL_RTC_SetTime(&hrtc, &nowtime, RTC_FORMAT_BIN);
}
void RTC_Init(void)
{
    MX_RTC_Init();
}
