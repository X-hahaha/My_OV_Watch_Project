#include "FreeRTOS.h"
#include "task.h"
#include "HWDataAccess.h"
#include "Diag.h"
#include "RingBuf.h"
#include "HeartRate.h"
#include "SensorInitTask.h"

#define NowTick() xTaskGetTickCount()
#define MIN(a, b) ((a) < (b) ? (a) : (b))   

typedef enum
{
    STEP_DONE = 0,
    STEP_PENDING = 1,
    STEP_FAIL = 2,
} StepStatus;

typedef struct {
    StepStatus  status;   /* STEP_DONE / STEP_PENDING / STEP_FAIL */
    uint32_t wait_ms;     /* 仅 PENDING 有效：过这么久再叫我 */
} StepResult;

typedef struct {
    uint32_t    SensorID;
    TickType_t  period;      /* 正常周期，tick 为单位，初始化时 pdMS_TO_TICKS 一次转好 */
    TickType_t  next_due;    /* 下次到期的绝对 tick */
    uint8_t     fail_count;
    TickType_t  backoff;     /* 当前退避间隔，初始 = period */
    StepResult (*step)(void);/* 非阻塞步进函数 */
} SensorJob;

StepResult RTC_Step(void)
{
    StepResult result;
    if(g_HW_Interface.RealTimeClock.Update_data())
    {
        result.status = STEP_FAIL;
    }
    else
    {
        result.status = STEP_DONE;
    }
    return result;
}
StepResult Power_Step(void)
{
    StepResult result;
    if(g_HW_Interface.Power.Update_data())
    {
        result.status = STEP_FAIL;
    }
    else
    {
        result.status = STEP_DONE;
    }
    return result;
}
StepResult IMU_Step(void)
{
    StepResult result;
    if(g_HW_Interface.IMU.Update_data())
    {
        result.status = STEP_FAIL;
    }
    else
    {
        result.status = STEP_DONE;
    }
    return result;
}
StepResult AHT_Step(void)
{
    static uint8_t status = 0;
    StepResult result = {0};
    float humi, temp;

    if(status == 0)//还未发起测量状态，发起测量
    {
        if(g_HW_Interface.AHT21.LaunchMeasure())
        {
            result.status = STEP_FAIL;
        }
        else
        {
            result.status = STEP_PENDING;
            result.wait_ms = AHT21_T_MEASURE_WAIT_MS;
            status = 1;
        }
    }
    else if(status == 1)//测量完成状态，获取测量结果
    {
        if(g_HW_Interface.AHT21.GetValue(&humi, &temp))
        {
            result.status = STEP_FAIL;
        }
        else
        {
            g_HW_Interface.AHT21.humidity = humi;
            g_HW_Interface.AHT21.temperature = temp;
            result.status = STEP_DONE;
        }
        status = 0;
    }
    return result;
}
StepResult Barometer_Step(void)
{
    StepResult result;
    if(g_HW_Interface.Barometer.Update_data())
    {
        result.status = STEP_FAIL;
    }
    else
    {
        result.status = STEP_DONE;
    }
    return result;
}
StepResult Compass_Step(void)
{
    StepResult result;
    if(g_HW_Interface.Ecompass.Update_data())
    {
        result.status = STEP_FAIL;
    }
    else
    {
        result.status = STEP_DONE;
    }
    return result;
}
StepResult HeartRate_Step(void)
{
    StepResult result;
    if(g_HW_Interface.HR_meter.Update_data())
    {
        result.status = STEP_FAIL;
    }
    else
    {
        float HR = HeartRateCalculate((float)g_HW_Interface.HR_meter.RawValue);
        //计算结果有效(非0)时才更新心率值
        if(HR) g_HW_Interface.HR_meter.HeartRate = (uint16_t)HR;
        result.status = STEP_DONE;
    }
    return result;
}

static SensorJob jobs[] = {
    { SENSOR_INIT_REALTIME,  pdMS_TO_TICKS(250),  0, 0, pdMS_TO_TICKS(250),  RTC_Step  },
    { SENSOR_INIT_POWER, pdMS_TO_TICKS(2000), 0, 0, pdMS_TO_TICKS(2000), Power_Step},
    { SENSOR_INIT_IMU,  pdMS_TO_TICKS(500),  0, 0, pdMS_TO_TICKS(500),  IMU_Step  },
    { SENSOR_INIT_AHT, pdMS_TO_TICKS(2000), 0, 0, pdMS_TO_TICKS(2000), AHT_Step  },
    { SENSOR_INIT_BAROMETER, pdMS_TO_TICKS(500), 0, 0, pdMS_TO_TICKS(500), Barometer_Step  },
    { SENSOR_INIT_ECOMPASS, pdMS_TO_TICKS(500), 0, 0, pdMS_TO_TICKS(500), Compass_Step  },
    { SENSOR_INIT_HR_Meter, pdMS_TO_TICKS(20), 0, 0, pdMS_TO_TICKS(20), HeartRate_Step  }
};

#define JOB_N sizeof(jobs)/sizeof(jobs[0]) 


extern TaskHandle_t SensorInitTaskHandle;

/**
 * @brief  传感器数据更新任务  
 * @note   各传感器的更新时间可以独立设置
 * @param parameters  无
 * @retval 无
 **/
void SensorDataUpdateTask(void *parameters)
{
    (void)parameters;
    TickType_t nowtick;
    if(g_HW_Interface.RealTimeClock.Update_data == NULL) FAIL(DIAG_FAIL_ARGU_ERROR);    //检查RealTimeClock接口是否为空指针
    if(g_HW_Interface.Power.Update_data == NULL)         FAIL(DIAG_FAIL_ARGU_ERROR);    //检查Power接口是否为空指针
    if(g_HW_Interface.IMU.Update_data == NULL)           FAIL(DIAG_FAIL_ARGU_ERROR);    //检查IMU接口是否为空指针
    if(g_HW_Interface.AHT21.GetValue == NULL)            FAIL(DIAG_FAIL_ARGU_ERROR);    //检查AHT21接口是否为空指针
    if(g_HW_Interface.AHT21.LaunchMeasure == NULL)       FAIL(DIAG_FAIL_ARGU_ERROR);    //检查AHT21接口是否为空指针
    if(g_HW_Interface.Barometer.Update_data == NULL)     FAIL(DIAG_FAIL_ARGU_ERROR);    //检查Barometer接口是否为空指针
    if(g_HW_Interface.Ecompass.Update_data == NULL)      FAIL(DIAG_FAIL_ARGU_ERROR);    //检查Compass接口是否为空指针
    if(g_HW_Interface.HR_meter.Update_data == NULL)      FAIL(DIAG_FAIL_ARGU_ERROR);    //检查HeartRate接口是否为空指针

    while(1)
    {
        nowtick = NowTick(); //获取唤醒的时间
        for(uint8_t i = 0; i < JOB_N; i++)//遍历所有的传感器是否到了更新的时间
        {
            SensorJob *j = &jobs[i];
            if ((int32_t)(nowtick - j->next_due) < 0) continue;//没到的传感器直接continue
            vTaskSuspendAll();//挂起调度器
            StepResult r = j->step();//到了的传感器执行步进函数，步进函数内更新传感器数据
            xTaskResumeAll();//恢复调度器，防止数据撕裂
            if (r.status == STEP_DONE) //更新成功
            {
                j->fail_count = 0;
                j->backoff = j->period;
                j->next_due += j->period;                          /* 绝对节拍，不累积漂移 */
                if ((int32_t)(nowtick - j->next_due) >= 0)         /* 落后超过一拍：丢欠账重新同步 */
                {
                    j->next_due = nowtick + j->period;
                }
            }
            else if (r.status == STEP_PENDING) //发送测量指令
            {
                j->next_due = nowtick + pdMS_TO_TICKS(r.wait_ms);  /* 两相等待，不算失败，两相分别为发送指令和更新数据 */
            }
            else //更新失败
            { /* STEP_FAIL */
                if (++j->fail_count >= 3) //连续3次更新失败通知初始化任务初始化
                {
                    xTaskNotify(SensorInitTaskHandle, j->SensorID, eSetBits);
                    j->fail_count = 0;//清零失败限度
                    j->backoff = MIN(j->backoff * 2, pdMS_TO_TICKS(5000)); /* 指数退避封顶5s */
                    j->next_due = nowtick + j->backoff;
                } 
                else 
                {
                    j->next_due += j->period;                  /* 偶发失败按原节拍重试 */
                }
            }
        }
        /*找最早到期（同样用带符号比较） */
        nowtick = NowTick();                             /* 重新取，处理已耗时 */
        TickType_t min_due = jobs[0].next_due;
        for (int i = 1; i < JOB_N; i++)
        {
            if ((int32_t)(jobs[i].next_due - min_due) < 0)
            {
                min_due = jobs[i].next_due;
            }
        }
        /* 睡眠时长钳位：过期==0，永不下溢 */
        int32_t sleep = (int32_t)(min_due - nowtick);
        if (sleep < 0) sleep = 0;

        /* 使用任务通知实现带事件唤醒的睡眠 */
        ulTaskNotifyTake(pdTRUE, (TickType_t)sleep);
        /* 醒来后不区分是超时还是事件，回到循环顶部统一按到期表处理 */
    }
}


