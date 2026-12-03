#include "Diag.h"
#include "main.h"
#include "lcd.h"
#include "boot.h"
volatile stats_t g_diag_stats;

void FAIL(DiagFail_t fail)
{
    uint8_t show = 1;
    /* 8x16 字体：字宽 8、字高 16，据此计算水平/垂直居中坐标 */
    uint16_t err_x = (LCD_W_pixel - (sizeof("Firmware Error!") - 1) * 8) / 2;
    uint16_t iap_x = (LCD_W_pixel - (sizeof("Press Key1 to IAP") - 1) * 8) / 2;
    uint16_t err_y = 122;
    uint16_t iap_y = 142;

    g_diag_stats.fail = fail;
    LCD_Fill(0, 0, LCD_X_MAX, LCD_Y_MAX, BLACK);  // 清屏


    while(1)
    {
        // 静态提示文字，只显示一次，不闪烁
        LCD_ShowString(iap_x, iap_y, (uint8_t*)"Press Key1 to IAP", WHITE, BLACK, LCD_FONT_8X16, LCD_FONT_MODE_NORMAL);

        // 仅 "Firmware Error!" 闪烁
        if(show)
        {
            LCD_ShowString(err_x, err_y, (uint8_t*)"Firmware Error!", WHITE, BLACK, LCD_FONT_8X16, LCD_FONT_MODE_NORMAL);
        }
        else
        {
            LCD_Fill(err_x, err_y, err_x + (sizeof("Firmware Error!") - 1) * 8 - 1, err_y + 15, BLACK);
        }
        show = !show;

        printf("Firmware Error!\n");

        if(HAL_GPIO_ReadPin(KEY1_GPIO_Port, KEY1_Pin) == GPIO_PIN_RESET)
        {
            HAL_Delay(3000);
            if(HAL_GPIO_ReadPin(KEY1_GPIO_Port, KEY1_Pin) == GPIO_PIN_RESET)
            {
                LCD_Fill(0, 0, LCD_X_MAX, LCD_Y_MAX, BLACK);  // 清屏
                IAP_Mode();
            }
        }

        HAL_Delay(500);  // 闪烁间隔
    }
}