#ifndef __KEY_TASK_H__  
#define __KEY_TASK_H__  

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "event_groups.h"
#include "key.h"



extern QueueHandle_t GUI_RefreshQueue;
extern key_instance_t Key1_instance;
extern key_instance_t Key2_instance;

void keyscan_task(void *parameters);





#endif


