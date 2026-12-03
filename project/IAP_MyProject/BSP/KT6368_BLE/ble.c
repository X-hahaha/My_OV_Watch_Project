#include "ble.h"
#include "main.h"
#include "usart.h"

uint8_t ble_rx_buf[26];

void BLE_Init(void)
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
	HAL_Delay(100);   /* 等 KT6368 上电启动 */
	// HAL_UARTEx_ReceiveToIdle_DMA(&huart1, ble_rx_buf, sizeof(ble_rx_buf) - 1);
}


void BLE_Disable(void)
{
	HAL_UART_AbortReceive(&huart1);   /* 停接收，关 IDLEIE，防止模块断电后 RX 浮空风暴 */
	HAL_GPIO_WritePin(BLE_EN_GPIO_Port, BLE_EN_Pin, GPIO_PIN_RESET);
}

