#ifndef __HIGHPASS_H__
#define __HIGHPASS_H__

#include <stdint.h>
#include <stddef.h>
typedef struct 
{
    float alpha;
    float y_prev;
    float x_prev;
    uint8_t is_first;
    uint8_t Initialized;
} highpass_filter_instance_t;


void HighPass_Init(highpass_filter_instance_t *instance, float alpha);
void HighPass_Process(highpass_filter_instance_t *instance, float x, float *y);
#endif
