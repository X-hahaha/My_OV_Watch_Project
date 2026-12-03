#include "ui_NavPage.h"
#include "HWDataAccess.h"
#include "stdio.h"
#include "stdint.h"

extern const lv_img_dsc_t ui_img_compass_needle_png;

lv_obj_t *ui_NavPage = NULL;
lv_obj_t *ui_CompassMeter = NULL;
lv_obj_t *ui_Compassneedle = NULL;
lv_obj_t *ui_AltitudeBtn = NULL;
lv_obj_t *ui_AltitudeLabel = NULL;
lv_obj_t *ui_CompassDirBtn = NULL;
lv_obj_t *ui_CompassDirLabel = NULL;
lv_timer_t *ui_NavPageTimer = NULL;


void ui_NavPage_timer_cb(lv_timer_t *timer)
{
    char strbuf[12];
    uint8_t update_flag = 0;
    static uint16_t direction_last = 0;
    uint16_t direction;
    static int16_t altitude;

    direction = (g_HW_Interface.Ecompass.yaw * 180.0f / PI);
    if(direction < 0) direction += 360;
    if(direction >= 0 && direction <= 360)
    {
        direction = (uint16_t)direction;
    }

    if((direction != direction_last) || (altitude != g_HW_Interface.Barometer.altitude))
    {
        altitude = g_HW_Interface.Barometer.altitude;
        update_flag = 1;
    }
    else
    {
        update_flag = 0;
    }
    
    if(update_flag)
    {
        //set text
        lv_img_set_angle(ui_Compassneedle, ((360 - direction) % 360) * 10);//表盘是顺时针角度递增的，但是指南针是逆时针递增的所以要用360减一下
        snprintf(strbuf, sizeof(strbuf), ":%d°", direction);
        lv_label_set_text(ui_CompassDirLabel, strbuf);

        //set text
        snprintf(strbuf, sizeof(strbuf), ":%dm", altitude);
        lv_label_set_text(ui_AltitudeLabel, strbuf);
    }
}

void ui_NavPage_Init(void)
{
    char strbuf[12];

	ui_NavPage = lv_obj_create(NULL);

    ui_CompassMeter = lv_meter_create(ui_NavPage);
    lv_obj_set_size(ui_CompassMeter, 230, 230);
    lv_obj_center(ui_CompassMeter);
    lv_obj_set_pos(ui_CompassMeter,0,-20);

    lv_meter_scale_t * scale_360 = lv_meter_add_scale(ui_CompassMeter);//外标尺
    lv_meter_set_scale_ticks(ui_CompassMeter, scale_360, 61, 1, 10, lv_palette_main(LV_PALETTE_GREY));
    lv_meter_set_scale_range(ui_CompassMeter, scale_360, 0, 360, 360, 0);

    lv_meter_scale_t * scale_12 = lv_meter_add_scale(ui_CompassMeter);  //内标尺
    lv_meter_set_scale_ticks(ui_CompassMeter, scale_12, 12, 0, 0, lv_palette_main(LV_PALETTE_GREY));
    lv_meter_set_scale_major_ticks(ui_CompassMeter, scale_12, 1, 2, 15, lv_color_white(), 15);
    lv_meter_set_scale_range(ui_CompassMeter, scale_12, 0, 330, 330, 270);

    ui_Compassneedle = lv_img_create(ui_CompassMeter);// 针部分
    lv_img_set_src(ui_Compassneedle, &ui_img_compass_needle_png);
    lv_obj_set_width(ui_Compassneedle, LV_SIZE_CONTENT);   /// 23
    lv_obj_set_height(ui_Compassneedle, LV_SIZE_CONTENT);    /// 171
    lv_obj_set_align(ui_Compassneedle, LV_ALIGN_CENTER);
    lv_obj_add_flag(ui_Compassneedle, LV_OBJ_FLAG_ADV_HITTEST);     /// Flags
    lv_obj_clear_flag(ui_Compassneedle, LV_OBJ_FLAG_SCROLLABLE);      /// Flags
    lv_img_set_angle(ui_Compassneedle, 450);//

    ui_AltitudeBtn = lv_btn_create(ui_NavPage);
    lv_obj_set_size(ui_AltitudeBtn, 100, 30);
    lv_obj_align_to(ui_AltitudeBtn,ui_CompassMeter,LV_ALIGN_BOTTOM_MID,60,50);
    lv_obj_add_flag(ui_AltitudeBtn, LV_OBJ_FLAG_SCROLL_ON_FOCUS);     /// Flags
    lv_obj_clear_flag(ui_AltitudeBtn, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);      /// Flags
    lv_obj_set_style_radius(ui_AltitudeBtn, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(ui_AltitudeBtn, lv_color_hex(0x808080), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_AltitudeBtn, 128, LV_PART_MAIN | LV_STATE_DEFAULT);

    ui_AltitudeLabel = lv_label_create(ui_AltitudeBtn);
    lv_obj_set_align(ui_AltitudeLabel,LV_ALIGN_LEFT_MID);
    lv_obj_set_pos(ui_AltitudeLabel,17,0);
    snprintf(strbuf, sizeof(strbuf), ":%dm", g_HW_Interface.Barometer.altitude);
    lv_label_set_text(ui_AltitudeLabel, strbuf);

    ui_CompassDirBtn = lv_btn_create(ui_NavPage);
    lv_obj_set_size(ui_CompassDirBtn, 100, 30);
    lv_obj_align_to(ui_CompassDirBtn,ui_CompassMeter,LV_ALIGN_BOTTOM_MID,-60,50);
    lv_obj_add_flag(ui_CompassDirBtn, LV_OBJ_FLAG_SCROLL_ON_FOCUS);     /// Flags
    lv_obj_clear_flag(ui_CompassDirBtn, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);      /// Flags
    lv_obj_set_style_radius(ui_CompassDirBtn, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(ui_CompassDirBtn, lv_color_hex(0x808080), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_CompassDirBtn, 128, LV_PART_MAIN | LV_STATE_DEFAULT);

    ui_CompassDirLabel = lv_label_create(ui_CompassDirBtn);
    lv_obj_set_align(ui_CompassDirLabel,LV_ALIGN_LEFT_MID);
    lv_obj_set_pos(ui_CompassDirLabel,17,0);
	snprintf(strbuf, sizeof(strbuf), ":%d°", 450);
    lv_label_set_text(ui_CompassDirLabel, strbuf);

    ui_NavPageTimer = lv_timer_create(ui_NavPage_timer_cb, 500,  NULL);
}

void ui_NavPage_Deinit(void)
{
    lv_timer_del(ui_NavPageTimer);
}

Page_t Page_Nav = {
    .page_obj = &ui_NavPage,
    .Init = ui_NavPage_Init,
    .DeInit = ui_NavPage_Deinit,
};

