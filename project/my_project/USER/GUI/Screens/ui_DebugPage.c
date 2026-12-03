#include "ui_DebugPage.h"
#include "HWDataAccess.h"
#include "stdio.h"
#include "stdint.h"
#include "math.h"


Page_t Page_Debug;
lv_obj_t *ui_DebugPage = NULL;
lv_obj_t *ui_StepNumLabel = NULL;
lv_obj_t *ui_StepNumBar = NULL;
lv_obj_t * ui_DropDownPanel = NULL;
lv_obj_t * ui_LightSlider = NULL;

lv_obj_t * ui_UpBGPanel = NULL;

lv_timer_t *ui_DebugPageTimer = NULL;

int ui_StepNumValue = 0;
uint8_t ui_LightSliderValue = 50;

/*-------------------------------------------- */
lv_obj_t *ui_TimeNumLabel = NULL;
lv_obj_t *ui_ImuAxNumLabel = NULL;
lv_obj_t *ui_ImuAyNumLabel = NULL;
lv_obj_t *ui_ImuAzNumLabel = NULL;
lv_obj_t *ui_ImuPitchNumLabel = NULL;
lv_obj_t *ui_ImuRollNumLabel = NULL;
lv_obj_t *ui_PowerNumLabel = NULL;
lv_obj_t *ui_AHT21TempNumLabel = NULL;
lv_obj_t *ui_AHT21HumiNumLabel = NULL;
lv_obj_t *ui_BaroAltNumLabel = NULL;
lv_obj_t *ui_BaroPressNumLabel = NULL;
lv_obj_t *ui_BaroTempNumLabel = NULL;
lv_obj_t *ui_CompassYawNumLabel = NULL;
lv_obj_t *ui_CompassPitchNumLabel = NULL;
lv_obj_t *ui_CompassRollNumLabel = NULL;
lv_obj_t *ui_CompassTempNumLabel = NULL;
lv_obj_t *ui_HRNumLabel = NULL;
lv_obj_t *ui_PPMCNumLabel = NULL;
lv_obj_t *ui_ImuMagNumLabel = NULL;        /* IMU 三轴加速度合模 sqrt(Ax^2+Ay^2+Az^2)，单位 LSB */
lv_obj_t *ui_ImuCalibNumLabel = NULL;      /* IMU RAM 校准状态与本次生效 offset */
lv_obj_t *ui_CompassAccNumLabel = NULL;    /* LSM303 内置加速度 AccX/Y/Z 原始值 */

/* 调试总览新增：7 个模块的连接状态 CE(ConnectionError) 与补充数据 label */
lv_obj_t *ui_RTCCENumLabel = NULL;
lv_obj_t *ui_PowerCENumLabel = NULL;
lv_obj_t *ui_ImuCENumLabel = NULL;
lv_obj_t *ui_AHTCENumLabel = NULL;
lv_obj_t *ui_BaroCENumLabel = NULL;
lv_obj_t *ui_CompassCENumLabel = NULL;
lv_obj_t *ui_HRCENumLabel = NULL;
lv_obj_t *ui_PowerChargeNumLabel = NULL;   /* 充电状态 Charging */
lv_obj_t *ui_RTCWeekNumLabel = NULL;       /* 星期 WeekDay */
lv_obj_t *ui_ImuGyroNumLabel = NULL;       /* 陀螺仪合并值 Gx/Gy/Gz（BSP 读取未实现，缓存恒 0） */
/*-------------------------------------------- */

/* 调试总览：在指定模块容器内创建 CE 标签，初始橙色占位，首次定时刷新后按 0/非0 变绿/红 */
static lv_obj_t *DebugPage_CreateCE(lv_obj_t *parent)
{
    lv_obj_t *ce_label = lv_label_create(parent);
    lv_obj_set_width(ce_label, LV_SIZE_CONTENT);
    lv_obj_set_height(ce_label, LV_SIZE_CONTENT);
    lv_label_set_text(ce_label, "CE:--");
    lv_obj_set_style_text_color(ce_label, lv_color_hex(0xFFA000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(ce_label, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    return ce_label;
}

/* 调试总览：刷新模块 CE(ConnectionError) 标签，0 显示绿色，非 0 显示红色 */
static void DebugPage_UpdateCE(lv_obj_t *label, uint8_t ce)
{
    char ce_buf[12];
    if(label == NULL) return;
    snprintf(ce_buf, sizeof(ce_buf), "CE:%u", (unsigned int)ce);
    lv_label_set_text(label, ce_buf);
    lv_obj_set_style_text_color(label,
        ce ? lv_color_hex(0xFF4040) : lv_color_hex(0x30D060),
        LV_PART_MAIN | LV_STATE_DEFAULT);
}

/* CAL 按钮点击回调：运行在 LVGL 任务，只置校准请求（非阻塞），实际阻塞采样由 SensorTask 完成 */
static void DebugPage_ImuCalBtn_EventHandler(lv_event_t *event)
{
    (void)event;
    (void)HW_IMU_RequestCalibration();
}

/* 刷新 IMU 校准状态标签：IDLE/RUN/OK(含 offset)/FAIL/LEVEL，并用颜色区分状态 */
static void DebugPage_UpdateImuCalib(lv_obj_t *label, uint8_t status,
                                    int32_t ox, int32_t oy, int32_t oz)
{
    char cal_buf[48];

    if(label == NULL) return;

    switch(status)
    {
        case HW_IMU_CAL_BUSY:
            snprintf(cal_buf, sizeof(cal_buf), "CAL:RUN..");
            lv_obj_set_style_text_color(label, lv_color_hex(0xFFA000), LV_PART_MAIN | LV_STATE_DEFAULT);
            break;
        case HW_IMU_CAL_OK:
            snprintf(cal_buf, sizeof(cal_buf), "CAL:OK %d/%d/%d", (int)ox, (int)oy, (int)oz);
            lv_obj_set_style_text_color(label, lv_color_hex(0x30D060), LV_PART_MAIN | LV_STATE_DEFAULT);
            break;
        case HW_IMU_CAL_FAIL:
            snprintf(cal_buf, sizeof(cal_buf), "CAL:FAIL");
            lv_obj_set_style_text_color(label, lv_color_hex(0xFF4040), LV_PART_MAIN | LV_STATE_DEFAULT);
            break;
        case HW_IMU_CAL_BADPOSE:
            snprintf(cal_buf, sizeof(cal_buf), "CAL:LEVEL?");
            lv_obj_set_style_text_color(label, lv_color_hex(0xFFA000), LV_PART_MAIN | LV_STATE_DEFAULT);
            break;
        case HW_IMU_CAL_IDLE:
        default:
            snprintf(cal_buf, sizeof(cal_buf), "CAL:IDLE");
            lv_obj_set_style_text_color(label, lv_color_hex(0x90A4AE), LV_PART_MAIN | LV_STATE_DEFAULT);
            break;
    }
    lv_label_set_text(label, cal_buf);
}

static void DebugPage_timer_cb(lv_timer_t *timer)
{
    char strbuf[40];
    int temp_x10, humi_x10, press_x10;

    /* 仅在 Debug 页处于栈顶时刷新 */
    if(Page_Get_NowPage()->page_obj != &ui_DebugPage)
    {
        return;
    }

    /* ===== RTC 时间（年月日 时分秒 + 星期） ===== */
    snprintf(strbuf, sizeof(strbuf), "20%02d-%02d-%02d %02d:%02d:%02d",
             (int)g_HW_Interface.RealTimeClock.nowdatetime.Year,
             (int)g_HW_Interface.RealTimeClock.nowdatetime.Month,
             (int)g_HW_Interface.RealTimeClock.nowdatetime.Date,
             (int)g_HW_Interface.RealTimeClock.nowdatetime.Hours,
             (int)g_HW_Interface.RealTimeClock.nowdatetime.Minutes,
             (int)g_HW_Interface.RealTimeClock.nowdatetime.Seconds);
    lv_label_set_text(ui_TimeNumLabel, strbuf);
    snprintf(strbuf, sizeof(strbuf), "W:%d", (int)g_HW_Interface.RealTimeClock.nowdatetime.WeekDay);
    lv_label_set_text(ui_RTCWeekNumLabel, strbuf);
    DebugPage_UpdateCE(ui_RTCCENumLabel, g_HW_Interface.RealTimeClock.ConnectionError);

    /* ===== IMU：步数 / 加速度原始值 / 姿态角(度) / 陀螺仪(驱动未实现，恒 0) ===== */
    snprintf(strbuf, sizeof(strbuf), "%d", (int)g_HW_Interface.IMU.Steps);
    lv_label_set_text(ui_StepNumLabel, strbuf);
    snprintf(strbuf, sizeof(strbuf), "%d", (int)g_HW_Interface.IMU.Ax);
    lv_label_set_text(ui_ImuAxNumLabel, strbuf);
    snprintf(strbuf, sizeof(strbuf), "%d", (int)g_HW_Interface.IMU.Ay);
    lv_label_set_text(ui_ImuAyNumLabel, strbuf);
    snprintf(strbuf, sizeof(strbuf), "%d", (int)g_HW_Interface.IMU.Az);
    lv_label_set_text(ui_ImuAzNumLabel, strbuf);
    snprintf(strbuf, sizeof(strbuf), "%d", (int)(g_HW_Interface.IMU.pitch * 180.0f / 3.1415926f));
    lv_label_set_text(ui_ImuPitchNumLabel, strbuf);
    snprintf(strbuf, sizeof(strbuf), "%d", (int)(g_HW_Interface.IMU.roll * 180.0f / 3.1415926f));
    lv_label_set_text(ui_ImuRollNumLabel, strbuf);
    snprintf(strbuf, sizeof(strbuf), "%d/%d/%d",
             (int)g_HW_Interface.IMU.Gx, (int)g_HW_Interface.IMU.Gy, (int)g_HW_Interface.IMU.Gz);
    lv_label_set_text(ui_ImuGyroNumLabel, strbuf);

    /* 三轴加速度合模（LSB）：水平静止且校准后理想值≈16384(1g)，用于快速判断数据是否正常上来及校准效果 */
    {
        float fmx = (float)g_HW_Interface.IMU.Ax;
        float fmy = (float)g_HW_Interface.IMU.Ay;
        float fmz = (float)g_HW_Interface.IMU.Az;
        int mag = (int)sqrtf(fmx * fmx + fmy * fmy + fmz * fmz);
        snprintf(strbuf, sizeof(strbuf), "MAG:%d", mag);
        lv_label_set_text(ui_ImuMagNumLabel, strbuf);
    }
    DebugPage_UpdateImuCalib(ui_ImuCalibNumLabel, g_HW_Interface.IMU.CalibStatus,
                            g_HW_Interface.IMU.CalibOffX, g_HW_Interface.IMU.CalibOffY,
                            g_HW_Interface.IMU.CalibOffZ);
    DebugPage_UpdateCE(ui_ImuCENumLabel, g_HW_Interface.IMU.ConnectionError);

    /* ===== 电源：剩余电量 / 充电状态 ===== */
    snprintf(strbuf, sizeof(strbuf), "%d%%", (int)g_HW_Interface.Power.Power_Remain);
    lv_label_set_text(ui_PowerNumLabel, strbuf);
    snprintf(strbuf, sizeof(strbuf), "CHG:%d", (int)g_HW_Interface.Power.Charging);
    lv_label_set_text(ui_PowerChargeNumLabel, strbuf);
    DebugPage_UpdateCE(ui_PowerCENumLabel, g_HW_Interface.Power.ConnectionError);

    /* ===== AHT21 温湿度（缓存为浮点，×10 定点显示一位小数） ===== */
    temp_x10 = (int)(g_HW_Interface.AHT21.temperature * 10.0f);
    snprintf(strbuf, sizeof(strbuf), "%d.%dC", temp_x10 / 10, (temp_x10 % 10 < 0) ? -(temp_x10 % 10) : (temp_x10 % 10));
    lv_label_set_text(ui_AHT21TempNumLabel, strbuf);
    humi_x10 = (int)(g_HW_Interface.AHT21.humidity * 10.0f);
    snprintf(strbuf, sizeof(strbuf), "%d.%d%%", humi_x10 / 10, (humi_x10 % 10 < 0) ? -(humi_x10 % 10) : (humi_x10 % 10));
    lv_label_set_text(ui_AHT21HumiNumLabel, strbuf);
    DebugPage_UpdateCE(ui_AHTCENumLabel, g_HW_Interface.AHT21.ConnectionError);

    /* ===== 气压计：海拔 m / 气压 Pa 转 hPa(一位小数) / 温度整数℃ ===== */
    snprintf(strbuf, sizeof(strbuf), "%dm", (int)g_HW_Interface.Barometer.altitude);
    lv_label_set_text(ui_BaroAltNumLabel, strbuf);
    press_x10 = (int)(g_HW_Interface.Barometer.pressure / 10.0f);  /* Pa→0.1hPa：hPa×10 = Pa/10 */
    snprintf(strbuf, sizeof(strbuf), "%d.%dhPa", press_x10 / 10, (press_x10 % 10 < 0) ? -(press_x10 % 10) : (press_x10 % 10));
    lv_label_set_text(ui_BaroPressNumLabel, strbuf);
    snprintf(strbuf, sizeof(strbuf), "%dC", (int)g_HW_Interface.Barometer.temperature);
    lv_label_set_text(ui_BaroTempNumLabel, strbuf);
    DebugPage_UpdateCE(ui_BaroCENumLabel, g_HW_Interface.Barometer.ConnectionError);

    /* ===== 电子罗盘：航向/俯仰/横滚(度) / 温度℃（BSP 已换算） ===== */
    snprintf(strbuf, sizeof(strbuf), "%d", (int)(g_HW_Interface.Ecompass.yaw * 180.0f / 3.1415926f));
    lv_label_set_text(ui_CompassYawNumLabel, strbuf);
    snprintf(strbuf, sizeof(strbuf), "%d", (int)(g_HW_Interface.Ecompass.pitch * 180.0f / 3.1415926f));
    lv_label_set_text(ui_CompassPitchNumLabel, strbuf);
    snprintf(strbuf, sizeof(strbuf), "%d", (int)(g_HW_Interface.Ecompass.roll * 180.0f / 3.1415926f));
    lv_label_set_text(ui_CompassRollNumLabel, strbuf);
    snprintf(strbuf, sizeof(strbuf), "%dC", (int)g_HW_Interface.Ecompass.Temp);
    lv_label_set_text(ui_CompassTempNumLabel, strbuf);
    snprintf(strbuf, sizeof(strbuf), "ACC:%d/%d/%d",
             (int)g_HW_Interface.Ecompass.AccX, (int)g_HW_Interface.Ecompass.AccY,
             (int)g_HW_Interface.Ecompass.AccZ);
    lv_label_set_text(ui_CompassAccNumLabel, strbuf);
    DebugPage_UpdateCE(ui_CompassCENumLabel, g_HW_Interface.Ecompass.ConnectionError);

    /* ===== 心率：BPM / 原始 ADC 值 ===== */
    snprintf(strbuf, sizeof(strbuf), "%d", (int)g_HW_Interface.HR_meter.HeartRate);
    lv_label_set_text(ui_HRNumLabel, strbuf);
    snprintf(strbuf, sizeof(strbuf), "%d", (int)g_HW_Interface.HR_meter.RawValue);
    lv_label_set_text(ui_PPMCNumLabel, strbuf);
    DebugPage_UpdateCE(ui_HRCENumLabel, g_HW_Interface.HR_meter.ConnectionError);
}

// static void DebugPage_timer_cb(lv_timer_t *timer)
// {
//     char strbuf[16];
//     if(Page_Get_NowPage()->page_obj  == &ui_DebugPage)
//     {
//         if(ui_StepNumValue != g_HW_Interface.IMU.Steps)
//         {
//             ui_StepNumValue = (int)g_HW_Interface.IMU.Steps;
//             snprintf(strbuf, sizeof(strbuf), "%d",ui_StepNumValue);
//             lv_label_set_text(ui_StepNumLabel, strbuf);
//             lv_bar_set_value(ui_StepNumBar, (uint32_t)((float)ui_StepNumValue / STEP_GOAL * 100), LV_ANIM_OFF);
//         }
//     }
// }
// static void ui_event_LightSlider(lv_event_t * e)
// {
//     lv_event_code_t event_code = lv_event_get_code(e);
//     lv_obj_t * target = lv_event_get_target(e);
//     if(event_code == LV_EVENT_VALUE_CHANGED)
//     {
//         ui_LightSliderValue = lv_slider_get_value(ui_LightSlider);
//         g_HW_Interface.LCD.SetLight(ui_LightSliderValue);
//     }
// }

static void ui_DebugPage_screen_init(void)
{
    char strbuf[32] = {0};
    ui_DebugPage = lv_obj_create(NULL);
    lv_obj_set_flex_flow(ui_DebugPage, LV_FLEX_FLOW_COLUMN);  // 让屏幕把子容器竖向排列
    lv_obj_add_flag(ui_DebugPage, LV_OBJ_FLAG_SCROLLABLE);    // 调试字段较多，允许整页上下滚动
    lv_obj_set_style_pad_all(ui_DebugPage, 2, LV_PART_MAIN);  // 缩小屏幕边距，一屏显示更多卡片
    lv_obj_set_style_pad_row(ui_DebugPage, 4, LV_PART_MAIN);  // 卡片之间的纵向间距


    // 创建一个time flex容器
    lv_obj_t *TIME_CONT = lv_obj_create(ui_DebugPage);
    /* 调试卡片：宽度铺满、横向流式自动换行，Debug 整页可上下滚动查看全部字段 */
    lv_obj_set_size(TIME_CONT, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_align(TIME_CONT, LV_ALIGN_TOP_LEFT); // 容器整体放在父左上角
    lv_obj_set_flex_flow(TIME_CONT, LV_FLEX_FLOW_ROW_WRAP);  // 横向排布，宽度不足自动换行
    lv_obj_set_style_pad_column(TIME_CONT, 6, LV_PART_MAIN);  // 同一行 label 之间的间距
    lv_obj_set_style_pad_row(TIME_CONT, 2, LV_PART_MAIN);     // 换行后各行之间的间距
    lv_obj_set_style_pad_all(TIME_CONT, 4, LV_PART_MAIN);     // 容器内边距
    lv_obj_set_style_bg_color(TIME_CONT, lv_color_hex(0x3278FF), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(TIME_CONT, LV_OPA_10, LV_PART_MAIN);
    lv_obj_set_style_border_width(TIME_CONT, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(TIME_CONT, lv_color_hex(0x3278FF), LV_PART_MAIN);
    lv_obj_set_style_border_opa(TIME_CONT, LV_OPA_40, LV_PART_MAIN);
    lv_obj_set_style_radius(TIME_CONT, 4, LV_PART_MAIN);

    /* RTC 模块连接状态 CE */
    ui_RTCCENumLabel = DebugPage_CreateCE(TIME_CONT);

    //Time: 文字label
    lv_obj_t *ui_TimeLabel = NULL;
    ui_TimeLabel = lv_label_create(TIME_CONT);
    lv_obj_set_width(ui_TimeLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_TimeLabel, LV_SIZE_CONTENT);
    lv_label_set_text(ui_TimeLabel, "Time:");
    lv_obj_set_style_text_color(ui_TimeLabel, lv_color_hex(0x3278FF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(ui_TimeLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

    // Time数字label
    ui_TimeNumLabel = lv_label_create(TIME_CONT);
    lv_obj_set_width(ui_TimeNumLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_TimeNumLabel, LV_SIZE_CONTENT);
    // 这里不需要 set_x / set_y / set_align，flex自动管位置
    snprintf(strbuf, sizeof(strbuf), "20%02d-%02d-%02d %02d:%02d:%02d",
            (int)g_HW_Interface.RealTimeClock.nowdatetime.Year,
            (int)g_HW_Interface.RealTimeClock.nowdatetime.Month,
            (int)g_HW_Interface.RealTimeClock.nowdatetime.Date,
            (int)g_HW_Interface.RealTimeClock.nowdatetime.Hours,
            (int)g_HW_Interface.RealTimeClock.nowdatetime.Minutes,
            (int)g_HW_Interface.RealTimeClock.nowdatetime.Seconds);
    lv_label_set_text(ui_TimeNumLabel, strbuf);

    // 星期数字label（定时回调刷新为 W:n，0=周日，具体定义见 RTC 驱动）
    ui_RTCWeekNumLabel = lv_label_create(TIME_CONT);
    lv_obj_set_width(ui_RTCWeekNumLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_RTCWeekNumLabel, LV_SIZE_CONTENT);
    lv_label_set_text(ui_RTCWeekNumLabel, "W:--");


    // 创建一个IMU flex容器
    lv_obj_t *IMU_CONT = lv_obj_create(ui_DebugPage);
    /* 调试卡片：宽度铺满 + 横向流式自动换行 */
    lv_obj_set_size(IMU_CONT, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_align(IMU_CONT, LV_ALIGN_TOP_LEFT); // 容器整体放在父左上角
    lv_obj_set_flex_flow(IMU_CONT, LV_FLEX_FLOW_ROW_WRAP);  // 横向排布，宽度不足自动换行
    lv_obj_set_style_pad_column(IMU_CONT, 6, LV_PART_MAIN);  // 同一行 label 之间的间距
    lv_obj_set_style_pad_row(IMU_CONT, 2, LV_PART_MAIN);
    lv_obj_set_style_pad_all(IMU_CONT, 4, LV_PART_MAIN);
    lv_obj_set_style_bg_color(IMU_CONT, lv_color_hex(0x3278FF), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(IMU_CONT, LV_OPA_10, LV_PART_MAIN);
    lv_obj_set_style_border_width(IMU_CONT, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(IMU_CONT, lv_color_hex(0x3278FF), LV_PART_MAIN);
    lv_obj_set_style_border_opa(IMU_CONT, LV_OPA_40, LV_PART_MAIN);
    lv_obj_set_style_radius(IMU_CONT, 4, LV_PART_MAIN);

    /* IMU 模块连接状态 CE（SensorTask 维护的连续错误计数，0=正常，>=3 会触发重新初始化） */
    ui_ImuCENumLabel = DebugPage_CreateCE(IMU_CONT);

    // Steps: 文字label
    lv_obj_t *ui_StepCnLabel = NULL;
    ui_StepCnLabel = lv_label_create(IMU_CONT);
    lv_obj_set_width(ui_StepCnLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_StepCnLabel, LV_SIZE_CONTENT);
    lv_label_set_text(ui_StepCnLabel, "Steps:");
    lv_obj_set_style_text_color(ui_StepCnLabel, lv_color_hex(0x3278FF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(ui_StepCnLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

    // 步数数字label
    ui_StepNumLabel = lv_label_create(IMU_CONT);
    lv_obj_set_width(ui_StepNumLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_StepNumLabel, LV_SIZE_CONTENT);
    // 这里不需要 set_x / set_y / set_align，flex自动管位置
    snprintf(strbuf, sizeof(strbuf), "%d", (int)g_HW_Interface.IMU.Steps);
    lv_label_set_text(ui_StepNumLabel, strbuf);
    // Ax: 文字label
    lv_obj_t *ui_ImuAxCnLabel = NULL;
    ui_ImuAxCnLabel = lv_label_create(IMU_CONT);
    lv_obj_set_width(ui_ImuAxCnLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_ImuAxCnLabel, LV_SIZE_CONTENT);
    lv_label_set_text(ui_ImuAxCnLabel, "Ax:");
    lv_obj_set_style_text_color(ui_ImuAxCnLabel, lv_color_hex(0x3278FF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(ui_ImuAxCnLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

    // Ax数字label
    ui_ImuAxNumLabel = lv_label_create(IMU_CONT);
    lv_obj_set_width(ui_ImuAxNumLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_ImuAxNumLabel, LV_SIZE_CONTENT);
    snprintf(strbuf, sizeof(strbuf), "%d", (int)g_HW_Interface.IMU.Ax);
    lv_label_set_text(ui_ImuAxNumLabel, strbuf);

    // Ay: 文字label
    lv_obj_t *ui_ImuAyCnLabel = NULL;
    ui_ImuAyCnLabel = lv_label_create(IMU_CONT);
    lv_obj_set_width(ui_ImuAyCnLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_ImuAyCnLabel, LV_SIZE_CONTENT);
    lv_label_set_text(ui_ImuAyCnLabel, "Ay:");
    lv_obj_set_style_text_color(ui_ImuAyCnLabel, lv_color_hex(0x3278FF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(ui_ImuAyCnLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

    // Ay数字label
    ui_ImuAyNumLabel = lv_label_create(IMU_CONT);
    lv_obj_set_width(ui_ImuAyNumLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_ImuAyNumLabel, LV_SIZE_CONTENT);
    snprintf(strbuf, sizeof(strbuf), "%d", (int)g_HW_Interface.IMU.Ay);
    lv_label_set_text(ui_ImuAyNumLabel, strbuf);

    // Az: 文字label
    lv_obj_t *ui_ImuAzCnLabel = NULL;
    ui_ImuAzCnLabel = lv_label_create(IMU_CONT);
    lv_obj_set_width(ui_ImuAzCnLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_ImuAzCnLabel, LV_SIZE_CONTENT);
    lv_label_set_text(ui_ImuAzCnLabel, "Az:");
    lv_obj_set_style_text_color(ui_ImuAzCnLabel, lv_color_hex(0x3278FF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(ui_ImuAzCnLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

    // Az数字label
    ui_ImuAzNumLabel = lv_label_create(IMU_CONT);
    lv_obj_set_width(ui_ImuAzNumLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_ImuAzNumLabel, LV_SIZE_CONTENT);
    snprintf(strbuf, sizeof(strbuf), "%d", (int)g_HW_Interface.IMU.Az);
    lv_label_set_text(ui_ImuAzNumLabel, strbuf);

    // Pitch: 文字label
    lv_obj_t *ui_ImuPitchCnLabel = NULL;
    ui_ImuPitchCnLabel = lv_label_create(IMU_CONT);
    lv_obj_set_width(ui_ImuPitchCnLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_ImuPitchCnLabel, LV_SIZE_CONTENT);
    lv_label_set_text(ui_ImuPitchCnLabel, "Pitch:");
    lv_obj_set_style_text_color(ui_ImuPitchCnLabel, lv_color_hex(0x3278FF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(ui_ImuPitchCnLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

    // Pitch数字label
    ui_ImuPitchNumLabel = lv_label_create(IMU_CONT);
    lv_obj_set_width(ui_ImuPitchNumLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_ImuPitchNumLabel, LV_SIZE_CONTENT);
    snprintf(strbuf, sizeof(strbuf), "%d", (int)(g_HW_Interface.IMU.pitch * 180.0f / 3.1415926f));
    lv_label_set_text(ui_ImuPitchNumLabel, strbuf);

    // Roll: 文字label
    lv_obj_t *ui_ImuRollCnLabel = NULL;
    ui_ImuRollCnLabel = lv_label_create(IMU_CONT);
    lv_obj_set_width(ui_ImuRollCnLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_ImuRollCnLabel, LV_SIZE_CONTENT);
    lv_label_set_text(ui_ImuRollCnLabel, "Roll:");
    lv_obj_set_style_text_color(ui_ImuRollCnLabel, lv_color_hex(0x3278FF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(ui_ImuRollCnLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

    // Roll数字label
    ui_ImuRollNumLabel = lv_label_create(IMU_CONT);
    lv_obj_set_width(ui_ImuRollNumLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_ImuRollNumLabel, LV_SIZE_CONTENT);
    snprintf(strbuf, sizeof(strbuf), "%d", (int)(g_HW_Interface.IMU.roll * 180.0f / 3.1415926f));
    lv_label_set_text(ui_ImuRollNumLabel, strbuf);

    // Gyro: 文字label（注：HW 层 Get_Gyroscope 目前为 NULL，Gx/Gy/Gz 缓存不更新，显示恒 0）
    lv_obj_t *ui_ImuGyroCnLabel = NULL;
    ui_ImuGyroCnLabel = lv_label_create(IMU_CONT);
    lv_obj_set_width(ui_ImuGyroCnLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_ImuGyroCnLabel, LV_SIZE_CONTENT);
    lv_label_set_text(ui_ImuGyroCnLabel, "Gyro:");
    lv_obj_set_style_text_color(ui_ImuGyroCnLabel, lv_color_hex(0x3278FF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(ui_ImuGyroCnLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

    // 陀螺仪 Gx/Gy/Gz 合并数字label
    ui_ImuGyroNumLabel = lv_label_create(IMU_CONT);
    lv_obj_set_width(ui_ImuGyroNumLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_ImuGyroNumLabel, LV_SIZE_CONTENT);
    snprintf(strbuf, sizeof(strbuf), "%d/%d/%d",
             (int)g_HW_Interface.IMU.Gx, (int)g_HW_Interface.IMU.Gy, (int)g_HW_Interface.IMU.Gz);
    lv_label_set_text(ui_ImuGyroNumLabel, strbuf);

    // MAG 合模标题（数值在定时回调中由缓存 Ax/Ay/Az 计算，静止水平理想值≈16384）
    lv_obj_t *ui_ImuMagCnLabel = lv_label_create(IMU_CONT);
    lv_obj_set_width(ui_ImuMagCnLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_ImuMagCnLabel, LV_SIZE_CONTENT);
    lv_label_set_text(ui_ImuMagCnLabel, "MAG:");
    lv_obj_set_style_text_color(ui_ImuMagCnLabel, lv_color_hex(0x3278FF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(ui_ImuMagCnLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

    ui_ImuMagNumLabel = lv_label_create(IMU_CONT);
    lv_obj_set_width(ui_ImuMagNumLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_ImuMagNumLabel, LV_SIZE_CONTENT);
    lv_label_set_text(ui_ImuMagNumLabel, "--");

    // CAL 按钮：点击请求一次单面水平校准（IMU 印字面朝上放平，阻塞采样约 0.5s，结果仅存 RAM）
    lv_obj_t *ui_ImuCalBtn = lv_btn_create(IMU_CONT);
    lv_obj_set_size(ui_ImuCalBtn, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_all(ui_ImuCalBtn, 4, LV_PART_MAIN);
    lv_obj_t *ui_ImuCalBtnLabel = lv_label_create(ui_ImuCalBtn);
    lv_label_set_text(ui_ImuCalBtnLabel, "CAL");
    lv_obj_add_event_cb(ui_ImuCalBtn, DebugPage_ImuCalBtn_EventHandler, LV_EVENT_CLICKED, NULL);

    // CAL 状态/offset 标签（定时回调刷新 IDLE/RUN/OK/FAIL/LEVEL 与本次 offset）
    ui_ImuCalibNumLabel = lv_label_create(IMU_CONT);
    lv_obj_set_width(ui_ImuCalibNumLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_ImuCalibNumLabel, LV_SIZE_CONTENT);
    lv_label_set_text(ui_ImuCalibNumLabel, "CAL:IDLE");

    // 创建一个Power flex容器
    lv_obj_t *POWER_CONT = lv_obj_create(ui_DebugPage);
    /* 调试卡片：宽度铺满 + 横向流式自动换行 */
    lv_obj_set_size(POWER_CONT, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_align(POWER_CONT, LV_ALIGN_TOP_LEFT); // 容器整体放在父左上角
    lv_obj_set_flex_flow(POWER_CONT, LV_FLEX_FLOW_ROW_WRAP);  // 横向排布，宽度不足自动换行
    lv_obj_set_style_pad_column(POWER_CONT, 6, LV_PART_MAIN);
    lv_obj_set_style_pad_row(POWER_CONT, 2, LV_PART_MAIN);
    lv_obj_set_style_pad_all(POWER_CONT, 4, LV_PART_MAIN);
    lv_obj_set_style_bg_color(POWER_CONT, lv_color_hex(0x3278FF), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(POWER_CONT, LV_OPA_10, LV_PART_MAIN);
    lv_obj_set_style_border_width(POWER_CONT, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(POWER_CONT, lv_color_hex(0x3278FF), LV_PART_MAIN);
    lv_obj_set_style_border_opa(POWER_CONT, LV_OPA_40, LV_PART_MAIN);
    lv_obj_set_style_radius(POWER_CONT, 4, LV_PART_MAIN);

    /* 电源模块状态 CE（0=最近一次更新成功；HW_USE_BAT=0 裁剪时为 1） */
    ui_PowerCENumLabel = DebugPage_CreateCE(POWER_CONT);

    // Battery: 文字label
    lv_obj_t *ui_PowerCnLabel = NULL;
    ui_PowerCnLabel = lv_label_create(POWER_CONT);
    lv_obj_set_width(ui_PowerCnLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_PowerCnLabel, LV_SIZE_CONTENT);
    lv_label_set_text(ui_PowerCnLabel, "Battery:");
    lv_obj_set_style_text_color(ui_PowerCnLabel, lv_color_hex(0x3278FF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(ui_PowerCnLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

    // 电量数字label
    ui_PowerNumLabel = lv_label_create(POWER_CONT);
    lv_obj_set_width(ui_PowerNumLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_PowerNumLabel, LV_SIZE_CONTENT);
    snprintf(strbuf, sizeof(strbuf), "%d%%", (int)g_HW_Interface.Power.Power_Remain);
    lv_label_set_text(ui_PowerNumLabel, strbuf);

    // 充电状态label（定时刷新为 CHG:n，1=充电中，0=未充电）
    ui_PowerChargeNumLabel = lv_label_create(POWER_CONT);
    lv_obj_set_width(ui_PowerChargeNumLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_PowerChargeNumLabel, LV_SIZE_CONTENT);
    lv_label_set_text(ui_PowerChargeNumLabel, "CHG:--");
    lv_obj_set_style_text_color(ui_PowerChargeNumLabel, lv_color_hex(0x3278FF), LV_PART_MAIN | LV_STATE_DEFAULT);

    // 创建一个AHT21 flex容器
    lv_obj_t *AHT21_CONT = lv_obj_create(ui_DebugPage);
    /* 调试卡片：宽度铺满 + 横向流式自动换行 */
    lv_obj_set_size(AHT21_CONT, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_align(AHT21_CONT, LV_ALIGN_TOP_LEFT); // 容器整体放在父左上角
    lv_obj_set_flex_flow(AHT21_CONT, LV_FLEX_FLOW_ROW_WRAP);  // 横向排布，宽度不足自动换行
    lv_obj_set_style_pad_column(AHT21_CONT, 6, LV_PART_MAIN);
    lv_obj_set_style_pad_row(AHT21_CONT, 2, LV_PART_MAIN);
    lv_obj_set_style_pad_all(AHT21_CONT, 4, LV_PART_MAIN);
    lv_obj_set_style_bg_color(AHT21_CONT, lv_color_hex(0x3278FF), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(AHT21_CONT, LV_OPA_10, LV_PART_MAIN);
    lv_obj_set_style_border_width(AHT21_CONT, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(AHT21_CONT, lv_color_hex(0x3278FF), LV_PART_MAIN);
    lv_obj_set_style_border_opa(AHT21_CONT, LV_OPA_40, LV_PART_MAIN);
    lv_obj_set_style_radius(AHT21_CONT, 4, LV_PART_MAIN);

    /* AHT21 温湿度模块连接状态 CE */
    ui_AHTCENumLabel = DebugPage_CreateCE(AHT21_CONT);

    // Temp: 文字label
    lv_obj_t *ui_AHT21TempCnLabel = NULL;
    ui_AHT21TempCnLabel = lv_label_create(AHT21_CONT);
    lv_obj_set_width(ui_AHT21TempCnLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_AHT21TempCnLabel, LV_SIZE_CONTENT);
    lv_label_set_text(ui_AHT21TempCnLabel, "Temp:");
    lv_obj_set_style_text_color(ui_AHT21TempCnLabel, lv_color_hex(0x3278FF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(ui_AHT21TempCnLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

    // 温度数字label
    ui_AHT21TempNumLabel = lv_label_create(AHT21_CONT);
    lv_obj_set_width(ui_AHT21TempNumLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_AHT21TempNumLabel, LV_SIZE_CONTENT);
    int aht_temp_t = (int)(g_HW_Interface.AHT21.temperature * 10);
    snprintf(strbuf, sizeof(strbuf), "%d.%dC", aht_temp_t / 10, (aht_temp_t % 10 < 0) ? -(aht_temp_t % 10) : (aht_temp_t % 10));
    lv_label_set_text(ui_AHT21TempNumLabel, strbuf);

    // Humi: 文字label
    lv_obj_t *ui_AHT21HumiCnLabel = NULL;
    ui_AHT21HumiCnLabel = lv_label_create(AHT21_CONT);
    lv_obj_set_width(ui_AHT21HumiCnLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_AHT21HumiCnLabel, LV_SIZE_CONTENT);
    lv_label_set_text(ui_AHT21HumiCnLabel, "Humi:");
    lv_obj_set_style_text_color(ui_AHT21HumiCnLabel, lv_color_hex(0x3278FF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(ui_AHT21HumiCnLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

    // 湿度数字label
    ui_AHT21HumiNumLabel = lv_label_create(AHT21_CONT);
    lv_obj_set_width(ui_AHT21HumiNumLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_AHT21HumiNumLabel, LV_SIZE_CONTENT);
    int aht_humi_t = (int)(g_HW_Interface.AHT21.humidity * 10);
    snprintf(strbuf, sizeof(strbuf), "%d.%d%%", aht_humi_t / 10, (aht_humi_t % 10 < 0) ? -(aht_humi_t % 10) : (aht_humi_t % 10));
    lv_label_set_text(ui_AHT21HumiNumLabel, strbuf);

    // 创建一个Barometer flex容器
    lv_obj_t *BARO_CONT = lv_obj_create(ui_DebugPage);
    /* 调试卡片：宽度铺满 + 横向流式自动换行 */
    lv_obj_set_size(BARO_CONT, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_align(BARO_CONT, LV_ALIGN_TOP_LEFT); // 容器整体放在父左上角
    lv_obj_set_flex_flow(BARO_CONT, LV_FLEX_FLOW_ROW_WRAP);  // 横向排布，宽度不足自动换行
    lv_obj_set_style_pad_column(BARO_CONT, 6, LV_PART_MAIN);
    lv_obj_set_style_pad_row(BARO_CONT, 2, LV_PART_MAIN);
    lv_obj_set_style_pad_all(BARO_CONT, 4, LV_PART_MAIN);
    lv_obj_set_style_bg_color(BARO_CONT, lv_color_hex(0x3278FF), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(BARO_CONT, LV_OPA_10, LV_PART_MAIN);
    lv_obj_set_style_border_width(BARO_CONT, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(BARO_CONT, lv_color_hex(0x3278FF), LV_PART_MAIN);
    lv_obj_set_style_border_opa(BARO_CONT, LV_OPA_40, LV_PART_MAIN);
    lv_obj_set_style_radius(BARO_CONT, 4, LV_PART_MAIN);

    /* 气压计模块连接状态 CE */
    ui_BaroCENumLabel = DebugPage_CreateCE(BARO_CONT);

    // Alt: 文字label
    lv_obj_t *ui_BaroAltCnLabel = NULL;
    ui_BaroAltCnLabel = lv_label_create(BARO_CONT);
    lv_obj_set_width(ui_BaroAltCnLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_BaroAltCnLabel, LV_SIZE_CONTENT);
    lv_label_set_text(ui_BaroAltCnLabel, "Alt:");
    lv_obj_set_style_text_color(ui_BaroAltCnLabel, lv_color_hex(0x3278FF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(ui_BaroAltCnLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

    // 海拔数字label
    ui_BaroAltNumLabel = lv_label_create(BARO_CONT);
    lv_obj_set_width(ui_BaroAltNumLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_BaroAltNumLabel, LV_SIZE_CONTENT);
    snprintf(strbuf, sizeof(strbuf), "%dm", (int)g_HW_Interface.Barometer.altitude);
    lv_label_set_text(ui_BaroAltNumLabel, strbuf);

    // Press: 文字label
    lv_obj_t *ui_BaroPressCnLabel = NULL;
    ui_BaroPressCnLabel = lv_label_create(BARO_CONT);
    lv_obj_set_width(ui_BaroPressCnLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_BaroPressCnLabel, LV_SIZE_CONTENT);
    lv_label_set_text(ui_BaroPressCnLabel, "Press:");
    lv_obj_set_style_text_color(ui_BaroPressCnLabel, lv_color_hex(0x3278FF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(ui_BaroPressCnLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

    // 气压数字label（驱动输出 Pa，显示转 hPa 一位小数）
    ui_BaroPressNumLabel = lv_label_create(BARO_CONT);
    lv_obj_set_width(ui_BaroPressNumLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_BaroPressNumLabel, LV_SIZE_CONTENT);
    int baro_press_x10 = (int)(g_HW_Interface.Barometer.pressure / 10.0f);  /* Pa→0.1hPa */
    snprintf(strbuf, sizeof(strbuf), "%d.%dhPa", baro_press_x10 / 10,
             (baro_press_x10 % 10 < 0) ? -(baro_press_x10 % 10) : (baro_press_x10 % 10));
    lv_label_set_text(ui_BaroPressNumLabel, strbuf);

    // BaroTemp: 文字label
    lv_obj_t *ui_BaroTempCnLabel = NULL;
    ui_BaroTempCnLabel = lv_label_create(BARO_CONT);
    lv_obj_set_width(ui_BaroTempCnLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_BaroTempCnLabel, LV_SIZE_CONTENT);
    lv_label_set_text(ui_BaroTempCnLabel, "Temp:");
    lv_obj_set_style_text_color(ui_BaroTempCnLabel, lv_color_hex(0x3278FF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(ui_BaroTempCnLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

    // 气压计温度数字label
    ui_BaroTempNumLabel = lv_label_create(BARO_CONT);
    lv_obj_set_width(ui_BaroTempNumLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_BaroTempNumLabel, LV_SIZE_CONTENT);
    snprintf(strbuf, sizeof(strbuf), "%dC", (int)g_HW_Interface.Barometer.temperature);
    lv_label_set_text(ui_BaroTempNumLabel, strbuf);

    // 创建一个Ecompass flex容器
    lv_obj_t *COMPASS_CONT = lv_obj_create(ui_DebugPage);
    /* 调试卡片：宽度铺满 + 横向流式自动换行 */
    lv_obj_set_size(COMPASS_CONT, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_align(COMPASS_CONT, LV_ALIGN_TOP_LEFT); // 容器整体放在父左上角
    lv_obj_set_flex_flow(COMPASS_CONT, LV_FLEX_FLOW_ROW_WRAP);  // 横向排布，宽度不足自动换行
    lv_obj_set_style_pad_column(COMPASS_CONT, 6, LV_PART_MAIN);
    lv_obj_set_style_pad_row(COMPASS_CONT, 2, LV_PART_MAIN);
    lv_obj_set_style_pad_all(COMPASS_CONT, 4, LV_PART_MAIN);
    lv_obj_set_style_bg_color(COMPASS_CONT, lv_color_hex(0x3278FF), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(COMPASS_CONT, LV_OPA_10, LV_PART_MAIN);
    lv_obj_set_style_border_width(COMPASS_CONT, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(COMPASS_CONT, lv_color_hex(0x3278FF), LV_PART_MAIN);
    lv_obj_set_style_border_opa(COMPASS_CONT, LV_OPA_40, LV_PART_MAIN);
    lv_obj_set_style_radius(COMPASS_CONT, 4, LV_PART_MAIN);

    /* 电子罗盘模块连接状态 CE */
    ui_CompassCENumLabel = DebugPage_CreateCE(COMPASS_CONT);

    // Yaw: 文字label
    lv_obj_t *ui_CompassYawCnLabel = NULL;
    ui_CompassYawCnLabel = lv_label_create(COMPASS_CONT);
    lv_obj_set_width(ui_CompassYawCnLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_CompassYawCnLabel, LV_SIZE_CONTENT);
    lv_label_set_text(ui_CompassYawCnLabel, "Yaw:");
    lv_obj_set_style_text_color(ui_CompassYawCnLabel, lv_color_hex(0x3278FF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(ui_CompassYawCnLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

    // 航向角数字label
    ui_CompassYawNumLabel = lv_label_create(COMPASS_CONT);
    lv_obj_set_width(ui_CompassYawNumLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_CompassYawNumLabel, LV_SIZE_CONTENT);
    snprintf(strbuf, sizeof(strbuf), "%d", (int)(g_HW_Interface.Ecompass.yaw * 180.0f / 3.1415926f));
    lv_label_set_text(ui_CompassYawNumLabel, strbuf);

    // Pitch: 文字label
    lv_obj_t *ui_CompassPitchCnLabel = NULL;
    ui_CompassPitchCnLabel = lv_label_create(COMPASS_CONT);
    lv_obj_set_width(ui_CompassPitchCnLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_CompassPitchCnLabel, LV_SIZE_CONTENT);
    lv_label_set_text(ui_CompassPitchCnLabel, "Pitch:");
    lv_obj_set_style_text_color(ui_CompassPitchCnLabel, lv_color_hex(0x3278FF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(ui_CompassPitchCnLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

    // 俯仰角数字label
    ui_CompassPitchNumLabel = lv_label_create(COMPASS_CONT);
    lv_obj_set_width(ui_CompassPitchNumLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_CompassPitchNumLabel, LV_SIZE_CONTENT);
    snprintf(strbuf, sizeof(strbuf), "%d", (int)(g_HW_Interface.Ecompass.pitch * 180.0f / 3.1415926f));
    lv_label_set_text(ui_CompassPitchNumLabel, strbuf);

    // Roll: 文字label
    lv_obj_t *ui_CompassRollCnLabel = NULL;
    ui_CompassRollCnLabel = lv_label_create(COMPASS_CONT);
    lv_obj_set_width(ui_CompassRollCnLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_CompassRollCnLabel, LV_SIZE_CONTENT);
    lv_label_set_text(ui_CompassRollCnLabel, "Roll:");
    lv_obj_set_style_text_color(ui_CompassRollCnLabel, lv_color_hex(0x3278FF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(ui_CompassRollCnLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

    // 横滚角数字label
    ui_CompassRollNumLabel = lv_label_create(COMPASS_CONT);
    lv_obj_set_width(ui_CompassRollNumLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_CompassRollNumLabel, LV_SIZE_CONTENT);
    snprintf(strbuf, sizeof(strbuf), "%d", (int)(g_HW_Interface.Ecompass.roll * 180.0f / 3.1415926f));
    lv_label_set_text(ui_CompassRollNumLabel, strbuf);

    // CompTemp: 文字label
    lv_obj_t *ui_CompassTempCnLabel = NULL;
    ui_CompassTempCnLabel = lv_label_create(COMPASS_CONT);
    lv_obj_set_width(ui_CompassTempCnLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_CompassTempCnLabel, LV_SIZE_CONTENT);
    lv_label_set_text(ui_CompassTempCnLabel, "Temp:");
    lv_obj_set_style_text_color(ui_CompassTempCnLabel, lv_color_hex(0x3278FF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(ui_CompassTempCnLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

    // 指南针温度数字label
    ui_CompassTempNumLabel = lv_label_create(COMPASS_CONT);
    lv_obj_set_width(ui_CompassTempNumLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_CompassTempNumLabel, LV_SIZE_CONTENT);
    snprintf(strbuf, sizeof(strbuf), "%dC", (int)g_HW_Interface.Ecompass.Temp);
    lv_label_set_text(ui_CompassTempNumLabel, strbuf);

    // 罗盘内置加速度标题（LSM303 内部独立加速度计，±4g 原始 LSB，随板子转动而变化）
    lv_obj_t *ui_CompassAccCnLabel = lv_label_create(COMPASS_CONT);
    lv_obj_set_width(ui_CompassAccCnLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_CompassAccCnLabel, LV_SIZE_CONTENT);
    lv_label_set_text(ui_CompassAccCnLabel, "ACC:");
    lv_obj_set_style_text_color(ui_CompassAccCnLabel, lv_color_hex(0x3278FF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(ui_CompassAccCnLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

    ui_CompassAccNumLabel = lv_label_create(COMPASS_CONT);
    lv_obj_set_width(ui_CompassAccNumLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_CompassAccNumLabel, LV_SIZE_CONTENT);
    lv_label_set_text(ui_CompassAccNumLabel, "--/--/--");

    // 创建一个HR_meter flex容器
    lv_obj_t *HR_CONT = lv_obj_create(ui_DebugPage);
    /* 调试卡片：宽度铺满 + 横向流式自动换行 */
    lv_obj_set_size(HR_CONT, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_align(HR_CONT, LV_ALIGN_TOP_LEFT); // 容器整体放在父左上角
    lv_obj_set_flex_flow(HR_CONT, LV_FLEX_FLOW_ROW_WRAP);  // 横向排布，宽度不足自动换行
    lv_obj_set_style_pad_column(HR_CONT, 6, LV_PART_MAIN);
    lv_obj_set_style_pad_row(HR_CONT, 2, LV_PART_MAIN);
    lv_obj_set_style_pad_all(HR_CONT, 4, LV_PART_MAIN);
    lv_obj_set_style_bg_color(HR_CONT, lv_color_hex(0x3278FF), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(HR_CONT, LV_OPA_10, LV_PART_MAIN);
    lv_obj_set_style_border_width(HR_CONT, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(HR_CONT, lv_color_hex(0x3278FF), LV_PART_MAIN);
    lv_obj_set_style_border_opa(HR_CONT, LV_OPA_40, LV_PART_MAIN);
    lv_obj_set_style_radius(HR_CONT, 4, LV_PART_MAIN);

    /* 心率模块连接状态 CE */
    ui_HRCENumLabel = DebugPage_CreateCE(HR_CONT);

    // HR: 文字label
    lv_obj_t *ui_HRCnLabel = NULL;
    ui_HRCnLabel = lv_label_create(HR_CONT);
    lv_obj_set_width(ui_HRCnLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_HRCnLabel, LV_SIZE_CONTENT);
    lv_label_set_text(ui_HRCnLabel, "HR:");
    lv_obj_set_style_text_color(ui_HRCnLabel, lv_color_hex(0x3278FF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(ui_HRCnLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

    // 心率数字label
    ui_HRNumLabel = lv_label_create(HR_CONT);
    lv_obj_set_width(ui_HRNumLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_HRNumLabel, LV_SIZE_CONTENT);
    snprintf(strbuf, sizeof(strbuf), "%d", (int)g_HW_Interface.HR_meter.HeartRate);
    lv_label_set_text(ui_HRNumLabel, strbuf);

        // PPM: 文字label
    lv_obj_t *ui_PPMCnLabel = NULL;   /* 变量名沿用历史命名，界面文案改为 RAW（EM7028 原始 ADC 值） */
    ui_PPMCnLabel = lv_label_create(HR_CONT);
    lv_obj_set_width(ui_PPMCnLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_PPMCnLabel, LV_SIZE_CONTENT);
    lv_label_set_text(ui_PPMCnLabel, "RAW:");
    lv_obj_set_style_text_color(ui_PPMCnLabel, lv_color_hex(0x3278FF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(ui_PPMCnLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

    // PPM数字label
    ui_PPMCNumLabel = lv_label_create(HR_CONT);
    lv_obj_set_width(ui_PPMCNumLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_PPMCNumLabel, LV_SIZE_CONTENT);
    snprintf(strbuf, sizeof(strbuf), "%d", (int)g_HW_Interface.HR_meter.RawValue);
    lv_label_set_text(ui_PPMCNumLabel, strbuf);

    ui_DebugPageTimer = lv_timer_create(DebugPage_timer_cb, 500,  NULL);
}


// static void ui_DebugPage_screen_init(void)
// {
//     char strbuf[16] = {0};
//     ui_DebugPage = lv_obj_create(NULL);
// /*步数*/
//     lv_obj_t *ui_StepCnLabel = NULL; 
//     ui_StepCnLabel = lv_label_create(ui_DebugPage);
//     lv_obj_set_width(ui_StepCnLabel, LV_SIZE_CONTENT);   /// 1
//     lv_obj_set_height(ui_StepCnLabel, LV_SIZE_CONTENT);    /// 1
//     // lv_obj_set_x(ui_StepCnLabel, -40);
//     // lv_obj_set_y(ui_StepCnLabel, -5);
//     lv_obj_set_align(ui_StepCnLabel, LV_ALIGN_TOP_LEFT);
//     lv_label_set_text(ui_StepCnLabel, "Steps:");
//     lv_obj_set_style_text_color(ui_StepCnLabel, lv_color_hex(0x3278FF), LV_PART_MAIN | LV_STATE_DEFAULT);
//     lv_obj_set_style_text_opa(ui_StepCnLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

//     ui_StepNumLabel = lv_label_create(ui_DebugPage);
//     lv_obj_set_width(ui_StepNumLabel, LV_SIZE_CONTENT);   /// 1
//     lv_obj_set_height(ui_StepNumLabel, LV_SIZE_CONTENT);    /// 1
//     lv_obj_set_align(ui_StepNumLabel, LV_ALIGN_TOP_LEFT);
//     lv_obj_set_x(ui_StepNumLabel, lv_obj_get_width(ui_StepCnLabel) + 6);
//     lv_obj_set_y(ui_StepNumLabel, 0);
//     sprintf(strbuf,"%d", (int)g_HW_Interface.IMU.Steps);
//     lv_label_set_text(ui_StepNumLabel, strbuf);

//     ui_StepNumBar = lv_bar_create(ui_DebugPage);
//     lv_bar_set_value(ui_StepNumBar, (uint32_t)((float)ui_StepNumValue / STEP_GOAL * 100), LV_ANIM_OFF);
//     lv_obj_set_width(ui_StepNumBar, 200);
//     lv_obj_set_height(ui_StepNumBar, 10);
//     lv_obj_set_x(ui_StepNumBar, 0);
//     lv_obj_set_y(ui_StepNumBar, 40);
//     lv_obj_set_align(ui_StepNumBar, LV_ALIGN_CENTER);
//     lv_obj_set_style_bg_color(ui_StepNumBar, lv_color_hex(0x3278FF), LV_PART_INDICATOR | LV_STATE_DEFAULT);
//     lv_obj_set_style_bg_opa(ui_StepNumBar, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);

//     uiANgleLabel = lv_label_create(ui_DebugPage);
//     lv_obj_set_width(uiANgleLabel, LV_SIZE_CONTENT);   /// 1
//     lv_obj_set_height(uiANgleLabel, LV_SIZE_CONTENT);    /// 1
//     lv_obj_set_x(uiANgleLabel, -100);
//     lv_obj_set_y(uiANgleLabel, 60);
//     lv_obj_set_align(uiANgleLabel, LV_ALIGN_CENTER);
//     sprintf(strbuf,"%d", (int)g_HW_Interface.IMU.Steps);
//     lv_label_set_text(ui_StepNumLabel, strbuf);
//     // ui_DropDownPanel = lv_obj_create(ui_DebugPage);
//     // lv_obj_set_width(ui_DropDownPanel, 240);
//     // lv_obj_set_height(ui_DropDownPanel, 420);
//     // lv_obj_set_x(ui_DropDownPanel, 0);
//     // lv_obj_set_y(ui_DropDownPanel, -10);
//     // lv_obj_set_align(ui_DropDownPanel, LV_ALIGN_TOP_MID);
//     // lv_obj_scroll_by(ui_DropDownPanel,0,-130,LV_ANIM_OFF);
//     // lv_obj_clear_flag(ui_DropDownPanel, LV_OBJ_FLAG_SCROLL_ELASTIC | LV_OBJ_FLAG_SCROLL_CHAIN);      /// Flags
//     // //lv_obj_clear_flag(ui_DropDownPanel, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLL_ELASTIC | LV_OBJ_FLAG_SCROLL_CHAIN);      /// Flags
//     // lv_obj_set_scroll_dir(ui_DropDownPanel, LV_DIR_VER);
//     // lv_obj_set_style_bg_color(ui_DropDownPanel, lv_color_hex(0x323232), LV_PART_MAIN | LV_STATE_DEFAULT);
//     // lv_obj_set_style_bg_opa(ui_DropDownPanel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
//     // lv_obj_set_style_border_color(ui_DropDownPanel, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
//     // lv_obj_set_style_border_opa(ui_DropDownPanel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
//     // lv_obj_set_style_bg_opa(ui_DropDownPanel, 0, LV_PART_SCROLLBAR | LV_STATE_DEFAULT);
//     // lv_obj_set_style_bg_opa(ui_DropDownPanel, 0, LV_PART_SCROLLBAR | LV_STATE_SCROLLED);

//     // ui_UpBGPanel = lv_obj_create(ui_DropDownPanel);
//     // lv_obj_set_width(ui_UpBGPanel, 240);
//     // lv_obj_set_height(ui_UpBGPanel, 130);
//     // lv_obj_set_x(ui_UpBGPanel, 0);
//     // lv_obj_set_y(ui_UpBGPanel, -10);
//     // lv_obj_set_align(ui_UpBGPanel, LV_ALIGN_TOP_MID);
//     // lv_obj_clear_flag(ui_UpBGPanel, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);      /// Flags
//     // lv_obj_set_style_bg_color(ui_UpBGPanel, lv_color_hex(0x323232), LV_PART_MAIN | LV_STATE_DEFAULT);
//     // lv_obj_set_style_bg_opa(ui_UpBGPanel, 200, LV_PART_MAIN | LV_STATE_DEFAULT);

//     // ui_LightSlider = lv_slider_create(ui_DropDownPanel);
//     // lv_slider_set_value(ui_LightSlider, ui_LightSliderValue, LV_ANIM_OFF);
//     // if(lv_slider_get_mode(ui_LightSlider) == LV_SLIDER_MODE_RANGE) lv_slider_set_left_value(ui_LightSlider, 0, LV_ANIM_OFF);
//     // lv_obj_set_width(ui_LightSlider, 50);
//     // lv_obj_set_height(ui_LightSlider, 110);
// 	// lv_obj_set_x(ui_LightSlider, 0);
//     // lv_obj_set_y(ui_LightSlider, 5);
//     // lv_obj_set_align(ui_LightSlider, LV_ALIGN_TOP_RIGHT);
//     // lv_obj_set_style_radius(ui_LightSlider, 15, LV_PART_MAIN | LV_STATE_DEFAULT);
//     // lv_obj_set_style_bg_color(ui_LightSlider, lv_color_hex(0x808080), LV_PART_MAIN | LV_STATE_DEFAULT);
//     // lv_obj_set_style_bg_opa(ui_LightSlider, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

//     // lv_obj_set_style_radius(ui_LightSlider, 0, LV_PART_INDICATOR | LV_STATE_DEFAULT);
//     // lv_obj_set_style_bg_color(ui_LightSlider, lv_color_hex(0x3264C8), LV_PART_INDICATOR | LV_STATE_DEFAULT);
//     // lv_obj_set_style_bg_opa(ui_LightSlider, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);

//     // lv_obj_set_style_bg_color(ui_LightSlider, lv_color_hex(0x000000), LV_PART_KNOB | LV_STATE_DEFAULT);
//     // lv_obj_set_style_bg_opa(ui_LightSlider, 0, LV_PART_KNOB | LV_STATE_DEFAULT);


//     // lv_obj_add_event_cb(ui_LightSlider,ui_event_LightSlider, LV_EVENT_ALL, NULL);
//     ui_DebugPageTimer = lv_timer_create(DebugPage_timer_cb, 500,  NULL);
// }

static void ui_DebugPage_screen_deinit(void)
{
    lv_timer_del(ui_DebugPageTimer);
}


Page_t Page_Debug ={
    .page_obj = &ui_DebugPage,
    .Init = ui_DebugPage_screen_init,
    .DeInit = ui_DebugPage_screen_deinit
};