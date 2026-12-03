#include "FreeRTOS.h"
#include "task.h"
#include "stdio.h"
#include "HWDataAccess.h"
#include "string.h"
#include "usart.h"
#include "main.h"

#define VERSION_MAJOR 1
#define VERSION_MINOR 0
#define VERSION_PATCH 0
#define BOOT_MAGIC  0x4F564941U   /* "OVIA" */
#define META_ADDR   0x08008000U


struct CmdItem
{
    const char *cmd;
    void (*func)(struct CmdItem *cmd);
};

typedef struct CmdItem CmdItem_t;
typedef void (*cmd_func)(CmdItem_t *cmd);
typedef struct 
{ 
    uint32_t magic, boot_req, app_len, app_crc, ver; 
} BootMeta_t;


extern uint8_t ble_rx_buf[26];
CmdItem_t last_cmd;
volatile uint32_t ble_arm_status = 0xFFFFFFFF;   /* 最近一次挂接收的 HAL 返回值，供调试读 */





static void ov_func(CmdItem_t *cmd)
{
    printf("OK\r\n");
    last_cmd = *cmd;
}
static void version_func(CmdItem_t *cmd)
{
    printf("VERSION=v%d.%d.%d\r\n", VERSION_MAJOR, VERSION_MINOR, VERSION_PATCH);
    last_cmd = *cmd;
}
static void send_func(CmdItem_t *cmd)
{
    printf("data:%2d-%02d\r\n",g_HW_Interface.RealTimeClock.nowdatetime.Month,g_HW_Interface.RealTimeClock.nowdatetime.Date);
    printf("time:%02d:%02d:%02d\r\n",g_HW_Interface.RealTimeClock.nowdatetime.Hours,g_HW_Interface.RealTimeClock.nowdatetime.Minutes,g_HW_Interface.RealTimeClock.nowdatetime.Seconds);
    printf("humidity:%d%%\r\n",(int)g_HW_Interface.AHT21.humidity);
    printf("temperature:%d\r\n",(int)g_HW_Interface.AHT21.temperature);
    printf("Heart Rate:%d%%\r\n",(int)g_HW_Interface.HR_meter.HeartRate);
    printf("Step today:%d\r\n",(int)g_HW_Interface.IMU.Steps);
    last_cmd = *cmd;
}
static void st_func(CmdItem_t *cmd)
{
    printf("Plesae input time format: YYYY-MM-DD HH:MM:SS\r\n"); 
    last_cmd = *cmd;
}
static void iap_func(CmdItem_t *cmd)
{
    
    BootMeta_t m = {BOOT_MAGIC, 1, 0, 0, 0};
    FLASH_EraseInitTypeDef e = {0}; uint32_t err;
    e.TypeErase = FLASH_TYPEERASE_SECTORS;
    e.Sector = FLASH_SECTOR_2; e.NbSectors = 1;//擦除meta sector
    e.VoltageRange = FLASH_VOLTAGE_RANGE_3;
    if(HAL_FLASH_Unlock() != HAL_OK)
    {
        printf("HAL_FLASH_Unlock error\r\n");
        return;
    }
    if(HAL_FLASHEx_Erase(&e, &err) != HAL_OK)
    {
        printf("HAL_FLASHEx_Erase error\r\n");
        return;
    }
    uint32_t *p = (uint32_t *)&m;
    taskENTER_CRITICAL();
    for (int i = 0; i < 5; i++)
    {
        if(HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, META_ADDR + 4*i, p[i]) != HAL_OK)
        {
            printf("HAL_FLASH_Program error\r\n");
            return;
        }
    }
    taskEXIT_CRITICAL();   
    if(HAL_FLASH_Lock() != HAL_OK)
    {
        printf("HAL_FLASH_Lock error\r\n");
        return;
    }
    printf("IAP reboot\r\n");
    HAL_NVIC_SystemReset();
}
static CmdItem_t cmd_table[] = {{"OV", ov_func}, 
                                {"OV+Version", version_func}, 
                                {"OV+Send", send_func},
                                {"OV+ST", st_func},
                                {"OV+IAP", iap_func}};

static void set_time(char *time_str)
{
    int year;
    int mon,day,hour,min,sec;
    if(sscanf(time_str, "%d-%d-%d %d:%d:%d", &year, &mon, &day, &hour, &min, &sec) == 6)
    {
        year = year % 2000;
        if(year >= 0 && year <= 99 && mon >= 1 && mon <= 12 && day >= 1 && day <= 31 && hour >= 0 && hour <= 23 && min >= 0 && min <= 59 && sec >= 0 && sec <= 59)
        {
            g_HW_Interface.RealTimeClock.SetDate(year,mon,day);
            g_HW_Interface.RealTimeClock.SetTime(hour,min,sec);
            printf("Time set success\r\n");
            last_cmd.cmd = NULL;
        }
        else
        {
            printf("Time Value error\r\n");
        }
    }
    else
    {
        printf("Time format error\r\n");
    }
}

void MessageSendTask(void *parameter)
{
    while(1)
    {
        if(xTaskNotifyWait(UINT32_MAX, UINT32_MAX, NULL, pdMS_TO_TICKS(500)) != pdPASS)
        {
            /* 超时兜底：接收若已静默死亡（IDLEIE 被 HAL 清掉、不再产生通知）就重挂。
               这是唯一自愈路径，不可改回 portMAX_DELAY */
            if(huart1.ReceptionType != HAL_UART_RECEPTION_TOIDLE)
            {
                ble_arm_status = HAL_UARTEx_ReceiveToIdle_DMA(&huart1, ble_rx_buf, sizeof(ble_rx_buf) - 1);
            }
            continue;
        }
        for(uint8_t k = 0; k < sizeof(cmd_table) / sizeof(cmd_table[0]); k++)
        {
            if(strcmp((char *)ble_rx_buf, cmd_table[k].cmd) == 0)
            {
                cmd_table[k].func(&cmd_table[k]);
                goto LOOP_EXIT;
            }
        }
        if(strlen((char *)ble_rx_buf) == 19 && last_cmd.cmd != NULL && strcmp(last_cmd.cmd, "OV+ST") == 0)
        {
            set_time((char *)ble_rx_buf);
            goto LOOP_EXIT;
        }
        if(strlen((char *)ble_rx_buf) == sizeof(ble_rx_buf) - 1)
        {
            printf("command too long\r\n");
            goto LOOP_EXIT;
        }
        printf("unknown command\r\n");
        LOOP_EXIT:
        /* 任务上下文重挂接收：ISR 里重挂有时序竞态可能失败，这里兜底保证监听恢复 */
        ble_arm_status = HAL_UARTEx_ReceiveToIdle_DMA(&huart1, ble_rx_buf, sizeof(ble_rx_buf) - 1);
        continue;
    }
}




