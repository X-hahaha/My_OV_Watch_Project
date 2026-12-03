#ifndef __LVGL_TASK_H__
#define __LVGL_TASK_H__

typedef enum{
    KEY1_Short_Press = 0,
    KEY1_Long_Press = 1,
    KEY2_Short_Press = 2,
    KEY2_Long_Press = 3,
    GUI_REQ_CHARG_ENTER = 4,
    GUI_REQ_CHARG_EXIT = 5
}GUI_RefreshEvent_t;
void lvgl_scr_task(void* parameters);

#endif
