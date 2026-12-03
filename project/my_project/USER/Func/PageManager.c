#include "PageManager.h"
#include "ui_HomePage.h"
PageStack_t g_Page_PageStack = {0};


/*
 * @brief 初始化页面栈
 * @param PageStack 页面栈指针
 * @return None
 **/
static void PageStack_Init(PageStack_t *PageStack)
{
    PageStack->PageStackTop = 0;
}

/*
 * @brief 压页面栈
 * @param PageStack 页面栈指针
 * @param Page 页面
 * @return 压栈成功 true 压栈失败 false
 **/
static bool PageStack_Push(PageStack_t *PageStack, Page_t *Page)
{
    if(PageStack->PageStackTop > MAX_STACK_DEPTH - 1)
    {
        return false;
    }
    PageStack->PageStack[PageStack->PageStackTop++] = Page;
    return true;
}

/*
 * @brief 弹页面栈
 * @param PageStack 页面栈指针
 * @return 弹栈成功 true 弹栈失败 false
 **/
static bool PageStack_Pop(PageStack_t *PageStack)
{
    if(PageStack->PageStackTop <= 0) //栈底不可pop
    {
        return false;
    }
    PageStack->PageStackTop--;
    PageStack->PageStack[PageStack->PageStackTop]->DeInit();
    return true;
}

/*
 * @brief 判断页面栈是否为空
 * @param PageStack 页面栈指针
 * @return 1: 空 0: 不为空
 **/
static uint8_t PageStackIsEmpty(PageStack_t *PageStack)
{
    return PageStack->PageStackTop == 0; 
}

/*
 * @brief 获取页面栈顶部页面指针
 * @param PageStack 页面栈指针
 * @return 栈顶页面指针
 **/
static Page_t* get_top_page(PageStack_t *PageStack)
{
    if(PageStackIsEmpty(PageStack)) return NULL;
    return (PageStack->PageStack[PageStack->PageStackTop - 1]);
}

/*
 * @brief 获取当前页面指针
 * @param None
 * @return 当前页面指针
 **/
Page_t* Page_Get_NowPage(void)
{
    return get_top_page(&g_Page_PageStack);
}

/*
 * @brief 返回上一页
 * @param None
 * @return None
 **/
void Page_Back(void)
{
    if(PageStackIsEmpty(&g_Page_PageStack)) return;

    if(PageStack_Pop(&g_Page_PageStack) == false)
    {
        return;
    }
    else
    {
        g_Page_PageStack.PageStack[g_Page_PageStack.PageStackTop -1]->Init();
        lv_scr_load_anim(*g_Page_PageStack.PageStack[g_Page_PageStack.PageStackTop -1]->page_obj,
                         LV_SCR_LOAD_ANIM_MOVE_LEFT, 100, 0, true);
    }
}
/*
 * @brief 直接返回到首页
 * @param None
 * @return None
 **/
void Page_BackToBottom(void)
{
    if(PageStackIsEmpty(&g_Page_PageStack)) return;
    while(g_Page_PageStack.PageStackTop > 1)
    {
        PageStack_Pop(&g_Page_PageStack);
    }
    g_Page_PageStack.PageStack[g_Page_PageStack.PageStackTop -1]->Init();
    lv_scr_load_anim(*g_Page_PageStack.PageStack[g_Page_PageStack.PageStackTop -1]->page_obj,
                     LV_SCR_LOAD_ANIM_MOVE_RIGHT, 100, 0, true);
}

/*
 * @brief 加载页面
 * @param Page 页面指针
 * @return None
 **/
void Page_Load(Page_t *Page)
{
    if(g_Page_PageStack.PageStackTop >= MAX_STACK_DEPTH - 1) return;

    //如果堆栈非空，反初始化当前页面
    if(g_Page_PageStack.PageStackTop > 0)
    {
        g_Page_PageStack.PageStack[g_Page_PageStack.PageStackTop -1]->DeInit();
    }
    //压栈
    PageStack_Push(&g_Page_PageStack, Page);
    //初始化新页面
    g_Page_PageStack.PageStack[g_Page_PageStack.PageStackTop -1]->Init();
    //加载新页面    
    lv_scr_load_anim(*g_Page_PageStack.PageStack[g_Page_PageStack.PageStackTop -1]->page_obj, 
                     LV_SCR_LOAD_ANIM_MOVE_LEFT, 100, 0, true);
}
//======================================================

//======================================================
/*
 * @brief 初始化页面栈并加载首页
 * @param None
 * @return None
 **/
void Pages_Init(void)
{

    PageStack_Init(&g_Page_PageStack);
    PageStack_Push(&g_Page_PageStack, &Page_Home);
}


