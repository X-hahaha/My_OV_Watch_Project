#include "FreeRTOS.h"
#include "task.h"
#include "stdint.h"
#include "stdio.h"
#include "main.h"
#include "usart.h"
#include "Diag.h"
#include "DataSave.h"
#include "semphr.h"
#include "string.h"
#include "lvgl.h"
#include "PageManager.h"
#include "KeyTask.h"
#include "key.h"
#include "SensorTask.h"
#include "RunModeSelTask.h"
#include "iic_hal.h"
#include "SensorInitTask.h"
#include "DataSaveTask.h"
#include "lvgl_Task.h"
#include "ChargCheckTask.h"
#include "MessageSendTask.h"

TaskHandle_t keyscan_task_handle = NULL;
TaskHandle_t lvgl_scr_task_handle = NULL;
TaskHandle_t SensorDataUpdateTask_handle = NULL;
TaskHandle_t HeartRateDataUpdataTask_handle = NULL;
TaskHandle_t RunModeSelTask_handle = NULL;
TaskHandle_t SensorInitTaskHandle = NULL;
TaskHandle_t DataSaveTask_handle = NULL;
TaskHandle_t ChargCheckTask_handle = NULL;
TaskHandle_t MessageSendTask_handle = NULL;





void APP_Start(void)
{
    /* 开启蓝牙串口模块供电 */
//    HAL_GPIO_WritePin(BLE_EN_GPIO_Port, BLE_EN_Pin, GPIO_PIN_SET);  当前为st-link供电，如果开启蓝牙st-link带不动蓝牙与屏幕，结果就是当蓝牙发送数据时屏幕会闪烁
//    HAL_Delay(1000);

    
    GUI_RefreshQueue = xQueueCreate(10, sizeof(GUI_RefreshEvent_t));
    if(GUI_RefreshQueue == NULL)
    {
        FAIL(DIAG_FAIL_QueueCreate);
    }
    key_event_group_handle = xEventGroupCreate();
    if(key_event_group_handle == NULL)
    {
        FAIL(DIAG_FAIL_EventGroupCreate);
    }
    if((xTaskCreate(keyscan_task, "keyscan_task", 512, &Key1_instance, 3, &keyscan_task_handle)) != pdPASS)
    {
        FAIL(DIAG_FAIL_TaskCreate);
    }
    if((xTaskCreate(keyscan_task, "keyscan_task", 512, &Key2_instance, 3, &keyscan_task_handle)) != pdPASS)
    {
        FAIL(DIAG_FAIL_TaskCreate);
    }
    if((xTaskCreate(lvgl_scr_task, "lvgl_scr_task", 2048, NULL, 3, &lvgl_scr_task_handle)) != pdPASS)
    {
        FAIL(DIAG_FAIL_TaskCreate);
    }
    if((xTaskCreate(SensorDataUpdateTask, "SensorDataUpdateTask", 512, NULL, 2, &SensorDataUpdateTask_handle)) != pdPASS)   
    {       
        FAIL(DIAG_FAIL_TaskCreate); 
    }
    if((xTaskCreate(DataSaveTask, "DataSaveTask", 512, NULL, 2, &DataSaveTask_handle)) != pdPASS)   
    {
        FAIL(DIAG_FAIL_TaskCreate);
    }
    // if((xTaskCreate(HeartRateDataUpdataTask, "HeartRateDataUpdataTask", 512, NULL, 2, &HeartRateDataUpdataTask_handle)) != pdPASS)   
    // {
    //     FAIL(DIAG_FAIL_TaskCreate);
    // }
    if((xTaskCreate(SensorInitTask, "SensorInitTask", 256, NULL, 4, &SensorInitTaskHandle)) != pdPASS)
    {
        FAIL(DIAG_FAIL_TaskCreate);
    }
    if((xTaskCreate(ChargCheckTask, "ChargCheckTask", 256, NULL, 3, &ChargCheckTask_handle)) != pdPASS)
    {
        FAIL(DIAG_FAIL_TaskCreate);
    }
    if((xTaskCreate(MessageSendTask, "MessageSendTask", 256, NULL, 3, &MessageSendTask_handle)) != pdPASS)
    {
        FAIL(DIAG_FAIL_TaskCreate);
    }

    
    xTaskNotify(SensorInitTaskHandle, SENSOR_INIT_ALL, eSetBits);

    // if((xTaskCreate(RunModeSelTask, "RunModeSelTask", 256, NULL, 2, &RunModeSelTask_handle)) != pdPASS)
    // {
    //     FAIL(DIAG_FAIL_TaskCreate);
    // }

    /* 开启任务调度器 */   
    UserReady = 1;
    vTaskStartScheduler();
    FAIL(DIAG_FAIL_SchedulerReturn);    
}

int __io_putchar(int ch)
{
    
    HAL_UART_Transmit(&huart1, (uint8_t *)&ch, 1, HAL_MAX_DELAY);
    return ch;
}

