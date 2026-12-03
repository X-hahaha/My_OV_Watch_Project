#include "ui_EnvPage.h"
#include "HWDataAccess.h"
#include "stdio.h"
#include "stdint.h"


Page_t Page_Env;
lv_obj_t* ui_EnvPage = NULL; 
lv_obj_t *ui_EnvTempBar = NULL;
lv_obj_t *ui_EnvHumiBar = NULL;
lv_obj_t *ui_EnvTempNumLabel = NULL;
lv_obj_t *ui_EnvHumiNumLabel = NULL;

lv_timer_t * ui_EnvPageTimer;

void ui_EnvPage_timer_cb(struct _lv_timer_t *timer)
{
    char value_strbuf[20];
    uint8_t update_flag = 0;
    static float temp, humidity;
    int temp_x10, humi_x10;

    if((temp != g_HW_Interface.AHT21.temperature) || (humidity != g_HW_Interface.AHT21.humidity))
    {
        temp = g_HW_Interface.AHT21.temperature;
        humidity = g_HW_Interface.AHT21.humidity;
        update_flag = 1;
    }
    else
    {
        update_flag = 0;
    }

    if(update_flag)
    {
        /* 驱动输出本身就是浮点 ℃/%RH，先 ×10 转定点用于显示一位小数 */
        temp_x10 = (int)(temp * 10.0f);
        humi_x10 = (int)(humidity * 10.0f);

        /* 进度条量程分别为 -10~50℃ 与 0~100%，直接使用整数部分 */
        lv_bar_set_value(ui_EnvTempBar, (int32_t)temp, LV_ANIM_OFF);
        lv_bar_set_value(ui_EnvHumiBar, (int32_t)humidity, LV_ANIM_OFF);

        snprintf(value_strbuf, sizeof(value_strbuf), "%d.%d°C",
                 temp_x10 / 10, (temp_x10 % 10 < 0) ? -(temp_x10 % 10) : (temp_x10 % 10));
        lv_label_set_text(ui_EnvTempNumLabel, value_strbuf);

        snprintf(value_strbuf, sizeof(value_strbuf), "%d.%d%%",
                 humi_x10 / 10, (humi_x10 % 10 < 0) ? -(humi_x10 % 10) : (humi_x10 % 10));
        lv_label_set_text(ui_EnvHumiNumLabel, value_strbuf);
    }

}

static void ui_EnvPage_Init(void)
{
    char strbuf[16] = {0};
    ui_EnvPage = lv_obj_create(NULL);
    lv_obj_set_size(ui_EnvPage, LV_HOR_RES, LV_VER_RES);
    lv_obj_set_style_bg_color(ui_EnvPage, lv_color_hex(0xFFFFFF), 0); //白色

    /* 环境温度条 */
    ui_EnvTempBar = lv_bar_create(ui_EnvPage);
    lv_bar_set_range(ui_EnvTempBar, -10, 50);
    lv_bar_set_value(ui_EnvTempBar, (int32_t)g_HW_Interface.AHT21.temperature, LV_ANIM_OFF);
    lv_obj_set_width(ui_EnvTempBar, 20);
    lv_obj_set_height(ui_EnvTempBar, 150);
    lv_obj_set_x(ui_EnvTempBar, -50);
    lv_obj_set_y(ui_EnvTempBar, 0);
    lv_obj_set_align(ui_EnvTempBar, LV_ALIGN_CENTER);
    lv_obj_set_style_bg_color(ui_EnvTempBar, lv_color_hex(0xC80000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_EnvTempBar, 50, LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_obj_set_style_bg_color(ui_EnvTempBar, lv_color_hex(0xC83232), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_EnvTempBar, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);

    /* 环境湿度条 */
    ui_EnvHumiBar = lv_bar_create(ui_EnvPage);
    lv_bar_set_value(ui_EnvHumiBar, (int32_t)g_HW_Interface.AHT21.humidity, LV_ANIM_OFF);
    lv_obj_set_width(ui_EnvHumiBar, 20);
    lv_obj_set_height(ui_EnvHumiBar, 150);
    lv_obj_set_x(ui_EnvHumiBar, 50);
    lv_obj_set_y(ui_EnvHumiBar, 0);
    lv_obj_set_align(ui_EnvHumiBar, LV_ALIGN_CENTER);

    ui_EnvTempNumLabel = lv_label_create(ui_EnvPage);
    lv_obj_set_width(ui_EnvTempNumLabel, LV_SIZE_CONTENT);   /// 1
    lv_obj_set_height(ui_EnvTempNumLabel, LV_SIZE_CONTENT);    /// 1
    lv_obj_set_x(ui_EnvTempNumLabel, -50);
    lv_obj_set_y(ui_EnvTempNumLabel, 100);
    lv_obj_set_align(ui_EnvTempNumLabel, LV_ALIGN_CENTER);
    int env_temp_x10 = (int)(g_HW_Interface.AHT21.temperature * 10.0f);
    snprintf(strbuf, sizeof(strbuf), "%d.%d°C", env_temp_x10 / 10,
             (env_temp_x10 % 10 < 0) ? -(env_temp_x10 % 10) : (env_temp_x10 % 10));
    lv_label_set_text(ui_EnvTempNumLabel, strbuf);
    // lv_obj_set_style_text_font(ui_EnvTempNumLabel, &ui_font_Cuyuan30, LV_PART_MAIN | LV_STATE_DEFAULT);

    ui_EnvHumiNumLabel = lv_label_create(ui_EnvPage);
    lv_obj_set_width(ui_EnvHumiNumLabel, LV_SIZE_CONTENT);   /// 1
    lv_obj_set_height(ui_EnvHumiNumLabel, LV_SIZE_CONTENT);    /// 1
    lv_obj_set_x(ui_EnvHumiNumLabel, 50);
    lv_obj_set_y(ui_EnvHumiNumLabel, 100);
    lv_obj_set_align(ui_EnvHumiNumLabel, LV_ALIGN_CENTER);
    int env_humi_x10 = (int)(g_HW_Interface.AHT21.humidity * 10.0f);
    snprintf(strbuf, sizeof(strbuf), "%d.%d%%", env_humi_x10 / 10,
             (env_humi_x10 % 10 < 0) ? -(env_humi_x10 % 10) : (env_humi_x10 % 10));
    lv_label_set_text(ui_EnvHumiNumLabel, strbuf);
    // lv_obj_set_style_text_font(ui_EnvHumiNumLabel, &ui_font_Cuyuan30, LV_PART_MAIN | LV_STATE_DEFAULT);

    ui_EnvPageTimer = lv_timer_create(ui_EnvPage_timer_cb, 500,  NULL);
}


void ui_EnvPage_Deinit(void)
{
    lv_timer_del(ui_EnvPageTimer);
}


Page_t Page_Env = {
    .page_obj = &ui_EnvPage,
    .Init = ui_EnvPage_Init,
    .DeInit = ui_EnvPage_Deinit,
};