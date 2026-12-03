#ifndef __RUN_MODE_SEL_TASK_H__
#define __RUN_MODE_SEL_TASK_H__
#include "FreeRTOS.h"
#include "task.h"
#include "HWDataAccess.h"
extern volatile TickType_t last_activity_tick;

#define PM_ReportActivity()       (last_activity_tick = xTaskGetTickCount())   //更新最后活动时间戳
#define ELAPSED_TICKS()           (xTaskGetTickCount() - last_activity_tick)

void RunModeSelTask(void *parameters);
#endif





