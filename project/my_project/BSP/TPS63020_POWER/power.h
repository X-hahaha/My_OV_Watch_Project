#ifndef __POWER_H__
#define __POWER_H__
#include "main.h"


void Power_ON();
void Power_OFF();
uint8_t Battery_IsCharging(void);
uint8_t Power_GetPower(void);
void Power_Init(void);

#endif
