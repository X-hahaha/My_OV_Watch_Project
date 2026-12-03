#include "main.h"
#include "adc.h"
#include "delay.h"
#define INTERNAL_RES            0.128
#define CHARGING_CUR                1


static void Power_Pins_Init()
{
	GPIO_InitTypeDef GPIO_InitStruct = {0};

  /* GPIO Ports Clock Enable */
    __HAL_RCC_GPIOA_CLK_ENABLE();

    /*Configure GPIO pin Output Level */
    HAL_GPIO_WritePin(POWER_EN_GPIO_Port, POWER_EN_Pin, GPIO_PIN_RESET);

    /*Configure GPIO pin : PA3 */
    GPIO_InitStruct.Pin = POWER_EN_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(POWER_EN_GPIO_Port, &GPIO_InitStruct);

    /*Configure GPIO pin : PA2 */
    GPIO_InitStruct.Pin = CHARG_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_IT_RISING_FALLING;
    GPIO_InitStruct.Pull = GPIO_PULLDOWN;
    HAL_GPIO_Init(CHARG_GPIO_Port, &GPIO_InitStruct);

    HAL_NVIC_SetPriority(EXTI2_IRQn, 5, 0);
    HAL_NVIC_EnableIRQ(EXTI2_IRQn);
}
void Power_ON()
{
	HAL_GPIO_WritePin(POWER_EN_GPIO_Port,POWER_EN_Pin,GPIO_PIN_SET);
}
void Power_OFF()
{
	HAL_GPIO_WritePin(POWER_EN_GPIO_Port,POWER_EN_Pin,GPIO_PIN_RESET);
}

static float Power_BatCheck_8times()
{
	uint32_t dat=0;
	uint8_t i;
	float BatVoltage;
    HAL_ADC_Start(&hadc1);
	for(i = 0; i < 8; i++)
	{
		if(HAL_ADC_PollForConversion(&hadc1,5) != HAL_OK)
		{
            return 0;
		}
		dat += HAL_ADC_GetValue(&hadc1);
		delay_ms(1);
        if(i < 7)
		{
			SET_BIT(ADC1->CR2, ADC_CR2_SWSTART); // 手动触发下一次
		}
	}
    HAL_ADC_Stop(&hadc1);
	dat = dat >> 3;//除以8，得到平均值
	BatVoltage = dat * 2 * 3.3 /4096; //有电阻分压，所以乘以2
	return BatVoltage;
}
uint8_t Battery_IsCharging(void) //1:charging
{
	return HAL_GPIO_ReadPin(CHARG_GPIO_Port, CHARG_Pin);
}
uint8_t Power_GetPower(void)
{
	uint8_t power = 0;
	float voltage;
	voltage = Power_BatCheck_8times();

	if(Battery_IsCharging())
	{voltage -= INTERNAL_RES * CHARGING_CUR;}

	if((voltage >= 4.2))
	{power = 100;}
	else if(voltage >= 4.06 && voltage <4.2)
	{power = 90;}
	else if(voltage >= 3.98 && voltage <4.06)
	{power = 80;}
	else if(voltage >= 3.92 && voltage <3.98)
	{power = 70;}
	else if(voltage >= 3.87 && voltage <3.92)
	{power = 60;}
	else if(voltage >= 3.82 && voltage <3.87)
	{power = 50;}
	else if(voltage >= 3.79 && voltage <3.82)
	{power = 40;}
	else if(voltage >= 3.77 && voltage <3.79)
	{power = 30;}
	else if(voltage >= 3.74 && voltage <3.77)
	{power = 20;}
	else if(voltage >= 3.68 && voltage <3.74)
	{power = 10;}
	else if(voltage >= 3.45 && voltage <3.68)
	{power = 5;}
	return power;
}

void Power_Init(void)
{
    Power_Pins_Init(); //初始化电源芯片上电的引脚
    Power_ON(); //上电电源芯片
}




