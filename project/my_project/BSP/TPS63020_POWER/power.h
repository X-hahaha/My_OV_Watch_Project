#ifndef __POWER_H__
#define __POWER_H__
#include "main.h"


void Power_Enable(void);
void Power_DisEnable(void);
uint8_t Power_ChargeCheck(void);
uint8_t Power_GetPower(void);
void Power_Init(void);

#endif
