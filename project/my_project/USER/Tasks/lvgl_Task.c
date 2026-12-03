#include "FreeRTOS.h"
#include "queue.h"
#include "lvgl_Task.h"
#include "stdint.h"
#include "lvgl.h"
#include "PageManager.h"
#include "ui_HomePage.h"
#include "ui_HeartRatePage.h"
#include "ui_EnvPage.h"
#include "ui_NavPage.h"
#include "ui_ChargPage.h"
#include "ui_DebugPage.h"
#include "ui_MenuPage.h"
extern QueueHandle_t GUI_RefreshQueue;

Page_t *page_dec_list[] = {&Page_Home, &Page_Menu};

void lvgl_scr_task(void* parameters)
{
    (void)parameters;
    GUI_RefreshEvent_t RefreshEvent;

    Pages_Init();
    //初始化新页面
    g_Page_PageStack.PageStack[g_Page_PageStack.PageStackTop -1]->Init();
    //加载新页面
    lv_scr_load(*g_Page_PageStack.PageStack[g_Page_PageStack.PageStackTop -1]->page_obj);

    while(1)
    {
        // 非阻塞接收：没有按键事件时也必须继续处理刷新和动画。
        if(xQueueReceive(GUI_RefreshQueue, &RefreshEvent, 0) == pdPASS)
        {
            if(RefreshEvent == KEY1_Short_Press)//key1短按切换下一页
            {
                Page_t *nowpage = Page_Get_NowPage();
                for(uint8_t k = 0; k < sizeof(page_dec_list) / sizeof(page_dec_list[0]); k++)
                {
                    if(nowpage == page_dec_list[k] && (k + 1U) < sizeof(page_dec_list) / sizeof(page_dec_list[0]))
                    {
                        Page_Load(page_dec_list[k + 1]); 
                        break;
                    }
                }
            }
            else if(RefreshEvent == KEY1_Long_Press)//key1长按返回上一页
            {
                Page_Back();
            }
            else if(RefreshEvent == KEY2_Short_Press && Page_Get_NowPage() == &Page_Home)//key2短按进Menu
            {
                Page_Load(&Page_Menu);
            }
            else if(RefreshEvent == KEY2_Long_Press)//key2长按返回首页
            {
                Page_BackToBottom();
            }
            else if(RefreshEvent == GUI_REQ_CHARG_ENTER && Page_Get_NowPage() != &Page_Charg)
            {
                Page_Load(&Page_Charg);
            }
            else if(RefreshEvent == GUI_REQ_CHARG_EXIT && Page_Get_NowPage() == &Page_Charg)
            {
                Page_Back();
            }
        }

        // 页面切换和 LVGL 刷新统一在本任务执行，避免并发访问。
        lv_timer_handler();
        vTaskDelay(pdMS_TO_TICKS(5));
    }
}