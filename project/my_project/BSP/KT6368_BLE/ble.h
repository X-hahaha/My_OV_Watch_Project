#ifndef __BLE_H__
#define __BLE_H__

#include "main.h"

#define CLK_EN     __HAL_RCC_GPIOA_CLK_ENABLE()

void BLE_GPIO_Init(void);
void BLE_Enable(void);
void BLE_Disable(void);

#endif
