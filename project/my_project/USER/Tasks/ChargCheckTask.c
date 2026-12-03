#include "FreeRTOS.h"
#include "task.h"
#include "ChargCheckTask.h"
#include "lvgl_Task.h"
#include "queue.h"
#include "HWDataAccess.h"
extern QueueHandle_t GUI_RefreshQueue;

void ChargCheckTask(void* pvParameters)
{
    while(1)
    {
        xTaskNotifyWait(UINT32_MAX, UINT32_MAX, NULL, portMAX_DELAY);
        vTaskDelay(pdMS_TO_TICKS(20));                       // 消除插拔抖动

        GUI_RefreshEvent_t req = g_HW_Interface.Power.IsCharging()
                                ? GUI_REQ_CHARG_ENTER : GUI_REQ_CHARG_EXIT;
        xQueueSend(GUI_RefreshQueue, &req, 0);                  // 满了就丢，电平可重读
    }
}


