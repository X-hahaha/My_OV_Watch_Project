#include "RunModeSelTask.h"

#include "KeyTask.h"

volatile TickType_t last_activity_tick = 0;


typedef enum
{
    RUN_MODE_NORMAL = 0,
    RUN_MODE_DIM = 1,
    RUN_MODE_SLEEP = 2
}RunModeSelState_t;

RunModeSelState_t run_mode_sel_state = RUN_MODE_NORMAL;



void RunModeSelTask(void *parameters)
{
    uint8_t RunMode = RUN_MODE_NORMAL;
    TickType_t EnterDim_Tick = 0;
    g_HW_Interface.LCD.LCD_SetLight(80);
    uint8_t hor = 0;
    uint8_t wrist_flag = 0;

    while(1)
    {
        switch (RunMode)
        {
        case RUN_MODE_NORMAL:
            if(ELAPSED_TICKS() > 1000)
            {
                RunMode = RUN_MODE_DIM;
                EnterDim_Tick = last_activity_tick;   
                g_HW_Interface.LCD.LCD_SetLight(5);
            }
            break;

        case RUN_MODE_DIM:
            if(EnterDim_Tick != last_activity_tick)
            {
                RunMode = RUN_MODE_NORMAL;
                g_HW_Interface.LCD.LCD_SetLight(80);
            }
            else if(ELAPSED_TICKS() > 3000)
            {
                RunMode = RUN_MODE_SLEEP;   
                g_HW_Interface.LCD.LCD_CloseLight(); //关闭背光
            }
            break;

        case RUN_MODE_SLEEP:
            vTaskSuspendAll();    //挂起调度器防止按键按下后唤醒CPU从而直接运行按键中断唤醒按键任务，此时进入按键任务系统时钟为HSI16MHz，而任务中的vTaskdelay是以100Mhz算的，因此时序会失真
            while(1)
            {
                g_HW_Interface.IMU.EnterLpSleepMode(20);//mpu6050进入低功耗模式
                CLEAR_BIT(SysTick->CTRL, SysTick_CTRL_TICKINT_Msk);//关闭systick中断
                HAL_PWR_EnterSTOPMode(PWR_MAINREGULATOR_ON, PWR_STOPENTRY_WFI); //进入停止模式
                /*唤醒从此处继续运行*/
                SystemClock_Config(); //重新配置系统时钟为100MHz
                SET_BIT(SysTick->CTRL, SysTick_CTRL_TICKINT_Msk);
                g_HW_Interface.IMU.ExitLpSleepMode();//MPU退出低功耗模式
                hor = g_HW_Interface.IMU.IsHorizontal();//判断是否水平
                if(hor)
                {
                    wrist_flag = 1; 
                }
                else
                {
                    wrist_flag = 0;
                }
                if(wrist_flag)
                {
                    g_HW_Interface.LCD.LCD_SetLight(80);//恢复亮度
                    last_activity_tick = xTaskGetTickCount();//更新最后活动时间戳
                    xTaskResumeAll(); //恢复调度器调度
                    RunMode = RUN_MODE_NORMAL; //返回正常模式
                    break;
                }
            }

            break;

        default:
            break;
        }
        vTaskDelay(100);
    }
}




