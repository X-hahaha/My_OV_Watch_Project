#ifndef __LOWPASS_H__
#define __LOWPASS_H__

#include <stdint.h>
#include <stddef.h>
typedef struct 
{
    float alpha;
    float y_prev;
    uint8_t is_first;
    uint8_t Initialized;
} lowpass_filter_instance_t;


void LowPass_Init(lowpass_filter_instance_t *instance, float alpha);
void LowPass_Process(lowpass_filter_instance_t *instance, float x, float *y);
#endif