#include "ui_HomePage.h"
#include "HWDataAccess.h"
#include "stdio.h"
#include "stdint.h"
#define STEP_GOAL 10000

Page_t Page_Home;
lv_obj_t *ui_HomePage = NULL;
lv_obj_t *ui_StepNumLabel = NULL;
lv_obj_t *ui_StepNumBar = NULL;
lv_timer_t *ui_HomePageTimer = NULL;

int ui_StepNumValue = 0;

static void HomePage_timer_cb(lv_timer_t *timer)
{
    char strbuf[16];
    if(Page_Get_NowPage()->page_obj  == &ui_HomePage)
    {
        if(ui_StepNumValue != g_HW_Interface.IMU.Steps)
        {
            ui_StepNumValue = (int)g_HW_Interface.IMU.Steps;
            snprintf(strbuf, sizeof(strbuf), "%d",ui_StepNumValue);
            lv_label_set_text(ui_StepNumLabel, strbuf);
            lv_bar_set_value(ui_StepNumBar, (uint32_t)((float)ui_StepNumValue / STEP_GOAL * 100), LV_ANIM_OFF);
        }
    }
}

static void ui_HomePage_screen_init(void)
{
    char strbuf[16] = {0};
    ui_HomePage = lv_obj_create(NULL);

    lv_obj_t *ui_StepCnLabel = NULL;
    ui_StepCnLabel = lv_label_create(ui_HomePage);
    lv_obj_set_width(ui_StepCnLabel, LV_SIZE_CONTENT);   /// 1
    lv_obj_set_height(ui_StepCnLabel, LV_SIZE_CONTENT);    /// 1
    lv_obj_set_x(ui_StepCnLabel, -40);
    lv_obj_set_y(ui_StepCnLabel, -5);
    lv_obj_set_align(ui_StepCnLabel, LV_ALIGN_CENTER);
    lv_label_set_text(ui_StepCnLabel, "Steps:");
    lv_obj_set_style_text_color(ui_StepCnLabel, lv_color_hex(0x3278FF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(ui_StepCnLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

    ui_StepNumLabel = lv_label_create(ui_HomePage);
    lv_obj_set_width(ui_StepNumLabel, LV_SIZE_CONTENT);   /// 1
    lv_obj_set_height(ui_StepNumLabel, LV_SIZE_CONTENT);    /// 1
    lv_obj_set_x(ui_StepNumLabel, -80);
    lv_obj_set_y(ui_StepNumLabel, 20);
    lv_obj_set_align(ui_StepNumLabel, LV_ALIGN_CENTER);
    sprintf(strbuf,"%d", (int)g_HW_Interface.IMU.Steps);
    lv_label_set_text(ui_StepNumLabel, strbuf);

    ui_StepNumBar = lv_bar_create(ui_HomePage);
    lv_bar_set_value(ui_StepNumBar, (uint32_t)((float)ui_StepNumValue / STEP_GOAL * 100), LV_ANIM_OFF);
    lv_obj_set_width(ui_StepNumBar, 200);
    lv_obj_set_height(ui_StepNumBar, 10);
    lv_obj_set_x(ui_StepNumBar, 0);
    lv_obj_set_y(ui_StepNumBar, 40);
    lv_obj_set_align(ui_StepNumBar, LV_ALIGN_CENTER);
    lv_obj_set_style_bg_color(ui_StepNumBar, lv_color_hex(0x3278FF), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_StepNumBar, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);

    ui_HomePageTimer = lv_timer_create(HomePage_timer_cb, 500,  NULL);
}

static void ui_HomePage_screen_deinit(void)
{
    lv_timer_del(ui_HomePageTimer);
}


Page_t Page_Home ={
    .page_obj = &ui_HomePage,
    .Init = ui_HomePage_screen_init,
    .DeInit = ui_HomePage_screen_deinit
};