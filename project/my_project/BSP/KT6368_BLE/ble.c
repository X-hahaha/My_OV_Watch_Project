#include "ble.h"

void BLE_GPIO_Init(void)
{

    GPIO_InitTypeDef GPIO_InitStruct = {0};

    CLK_EN;

    /*Configure GPIO pin Output Level */
    HAL_GPIO_WritePin(BLE_EN_GPIO_Port, BLE_EN_Pin, GPIO_PIN_RESET); // 关闭BLE

    GPIO_InitStruct.Pin = BLE_EN_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(BLE_EN_GPIO_Port, &GPIO_InitStruct);

}


void BLE_Enable(void)
{
	HAL_GPIO_WritePin(BLE_EN_GPIO_Port, BLE_EN_Pin, GPIO_PIN_SET);
}


void BLE_Disable(void)
{
	HAL_GPIO_WritePin(BLE_EN_GPIO_Port, BLE_EN_Pin, GPIO_PIN_RESET);
}

