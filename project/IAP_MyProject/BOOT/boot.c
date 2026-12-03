#include "boot.h"
#include "iap.h"
#include "stdint.h"
#include "main.h"
#include "Diag.h"
#include "lcd.h"
#include "stdio.h"
#include "tim.h"
#include "spi.h"
#include "usart.h"

typedef void (*pFunc)(void);
void Boot_JumpToApp(void)
{
    uint32_t sp = *(volatile uint32_t*)APP_ADDR;
    uint32_t pc = *(volatile uint32_t*)(APP_ADDR + 4);
    if ((sp < 0x20000000U || sp > 0x20020000U || (sp & 0x7U) != 0U)) FAIL(DIAG_FAIL_ARGU_ERROR);   /* SP 必须落在 RAM，否则 App 无效 */
    if ((pc & 1U) == 0U || pc < APP_ADDR) FAIL(DIAG_FAIL_ARGU_ERROR);   /* PC 必须是奇数，否则 App 无效 */
    __disable_irq();
    HAL_UART_AbortReceive(&huart1);   // 停掉挂着的接收，清 RXNEIE
    HAL_UART_DeInit(&huart1);         // 关 UE、清 CR1/2/3 + MspDeInit
    HAL_SPI_DeInit(&hspi1);
    HAL_TIM_PWM_DeInit(&htim3);
    /* 保证 SR 里的 IDLE/ORE 等也归零，等价于上电复位态 */
    __HAL_RCC_USART1_FORCE_RESET();  __HAL_RCC_USART1_RELEASE_RESET();
    __HAL_RCC_SPI1_FORCE_RESET();    __HAL_RCC_SPI1_RELEASE_RESET();
    __HAL_RCC_TIM3_FORCE_RESET();    __HAL_RCC_TIM3_RELEASE_RESET();

    for (int i = 0; i < 8; i++) { NVIC->ICER[i] = 0xFFFFFFFFU; NVIC->ICPR[i] = 0xFFFFFFFFU; }//清空NVIC挂起和中断使能，这里只操作外部中断
    
    SysTick->CTRL = 0U;
    SysTick->VAL  = 0U;    
    SCB->VTOR = APP_ADDR;
    __DSB(); __ISB();
    __set_MSP(sp);
    ((pFunc)pc)();//执行APP的Reset_Handler进入APP
}


uint8_t App_Valid(void)
{
    uint32_t sp = *(__IO uint32_t*)APP_ADDR;
    uint32_t pc = *(__IO uint32_t*)(APP_ADDR + 4);

    if (sp < 0x20000000U || sp > 0x20020000U || (sp & 0x7U) != 0U) return 0;/* SP 必须落在 RAM，否则 App 无效 */
    
    if ((pc & 1U) == 0U || pc < APP_ADDR || pc >= FLASH_HIGH_ADDR) return 0; /* PC 必须是奇数，否则 App 无效 */

    BootMeta_t *meta = (BootMeta_t *)META_ADDR;
    if (meta->magic != BOOT_MAGIC) return 0;
    if (meta->app_len == 0 || meta->app_len > 0x74000U) return 0;
    if(crc32((const uint8_t *)APP_ADDR, meta->app_len) != meta->app_crc) return 0;/*校验CRC32是否匹配*/


    return 1;
}

void IAP_Mode(void)
{
    IAP_Run();
}