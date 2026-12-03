#include "ui_MenuPage.h"

typedef struct { const char *name; Page_t *page; } MenuItem_t;

extern Page_t Page_Env;
extern Page_t Page_Nav;
extern Page_t Page_HeartRate;
extern Page_t Page_Debug;

static const MenuItem_t menu_items[] = {
    {"Environment", &Page_Env}, {"Compass", &Page_Nav},
    {"Heart Rate", &Page_HeartRate}, {"Debug", &Page_Debug},
};

static lv_obj_t *ui_MenuPage = NULL;

/* 所有入口共用的点击回调：user_data 是注册时塞入的目标页指针 */
static void Menu_Item_cb(lv_event_t *e)
{
    if(lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    Page_t *target = (Page_t *)lv_event_get_user_data(e);
    if(target != NULL) Page_Load(target);
}

static void ui_MenuPage_screen_init(void)
{
    ui_MenuPage = lv_obj_create(NULL);
    lv_obj_set_flex_flow(ui_MenuPage, LV_FLEX_FLOW_COLUMN);   /* 入口竖向排列 */
    lv_obj_set_style_pad_all(ui_MenuPage, 10, LV_PART_MAIN);
    lv_obj_set_style_pad_row(ui_MenuPage, 8, LV_PART_MAIN);

    for(uint8_t k = 0; k < sizeof(menu_items) / sizeof(menu_items[0]); k++)
    {
        lv_obj_t *btn = lv_btn_create(ui_MenuPage);
        lv_obj_set_size(btn, lv_pct(100), 56);
        lv_obj_clear_flag(btn, LV_OBJ_FLAG_SCROLLABLE);       /* 按钮自身不滚，让列表滚 */
        lv_obj_set_style_radius(btn, 8, LV_PART_MAIN);
        lv_obj_set_style_bg_color(btn, lv_color_hex(0x2A2A2A), LV_PART_MAIN);
        lv_obj_set_style_bg_color(btn, lv_color_hex(0x3278FF), LV_PART_MAIN | LV_STATE_PRESSED);

        lv_obj_t *label = lv_label_create(btn);
        lv_label_set_text(label, menu_items[k].name);
        lv_obj_set_style_text_color(label, lv_color_hex(0xFFFFFF), LV_PART_MAIN);
        lv_obj_center(label);

        /* 把目标页指针作为 user_data 贴在这个按钮上，回调里取回 */
        lv_obj_add_event_cb(btn, Menu_Item_cb, LV_EVENT_CLICKED, (void *)menu_items[k].page);
    }
}

static void ui_MenuPage_screen_deinit(void)
{
    /* 无 timer/私有资源：屏幕对象由 lv_scr_load_anim 的 auto_del 释放 */
}

Page_t Page_Menu = {
    .page_obj = &ui_MenuPage,
    .Init = ui_MenuPage_screen_init,
    .DeInit = ui_MenuPage_screen_deinit
};