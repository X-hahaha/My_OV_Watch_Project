#ifndef __PAGE_MANGER_H__
#define __PAGE_MANGER_H__

#include "lvgl.h"

#define MAX_STACK_DEPTH 8



typedef struct
{
    void (*Init)(void);
    void (*DeInit)(void);
    lv_obj_t **page_obj;
}Page_t;

typedef struct
{
    Page_t* PageStack[MAX_STACK_DEPTH];
    uint8_t PageStackTop;
}PageStack_t;

extern PageStack_t g_Page_PageStack;

Page_t* Page_Get_NowPage(void);
void Page_Back(void);
void Page_BackToBottom(void);
void Page_Load(Page_t *Page);
void Pages_Init(void);



#endif
