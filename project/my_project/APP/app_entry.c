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
#include "ui_EnvPage.h"
#include "ui_NavPage.h"
#include "SensorTask.h"
#include "ui_HomePage.h"
#include "ui_HeartRatePage.h"

Page_t *page_dec_list[] = {&Page_Home,  &Page_A, &Page_Env, &Page_Nav, &Page_HeartRate};


TaskHandle_t keyscan_task_handle = NULL;
TaskHandle_t lvgl_scr_task_handle = NULL;
TaskHandle_t SensorDataUpdateTask_handle = NULL;
TaskHandle_t HeartRateDataUpdataTask_handle = NULL;


void lvgl_scr_task(void* parameters)
{
    (void)parameters;
    KeyEvent_t key_press;
    uint8_t i = 0;
    while(1)
    {
        // 非阻塞接收：没有按键事件时也必须继续处理刷新和动画。
        if(xQueueReceive(key_queue_handle, &key_press, 0) == pdPASS)
        {
            if(key_press == KEY1_Short_Press &&
               (i + 1U) < sizeof(page_dec_list) / sizeof(page_dec_list[0]))
            {
                i++;
                Page_Load(page_dec_list[i]);
            }
            else if(key_press == KEY1_Long_Press && i > 0)
            {
                i--;
                Page_Back();
            }
        }

        // 页面切换和 LVGL 刷新统一在本任务执行，避免并发访问。
        lv_timer_handler();
        vTaskDelay(pdMS_TO_TICKS(5));
    }
}



void APP_Start(void)
{
    /* 开启蓝牙串口模块供电 */
//    HAL_GPIO_WritePin(BLE_EN_GPIO_Port, BLE_EN_Pin, GPIO_PIN_SET);  当前为st-link供电，如果开启蓝牙st-link带不动蓝牙与屏幕，结果就是当蓝牙发送数据时屏幕会闪烁
//    HAL_Delay(1000);

    Pages_Init();

    key_queue_handle = xQueueCreate(10, sizeof(KeyEvent_t));
    if(key_queue_handle == NULL)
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
    if((xTaskCreate(HeartRateDataUpdataTask, "HeartRateDataUpdataTask", 512, NULL, 2, &HeartRateDataUpdataTask_handle)) != pdPASS)   
    {
        FAIL(DIAG_FAIL_TaskCreate);
    }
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

