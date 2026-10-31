#include "highpass.h"



void HighPass_Init(highpass_filter_instance_t *instance, float alpha)
{
    if(instance == NULL || alpha < 0 || alpha > 1) return;
    instance->alpha = alpha;
    instance->y_prev = 0;
    instance->x_prev = 0;
    instance->is_first = 1;
    instance->Initialized = 1;
}



void HighPass_Process(highpass_filter_instance_t *instance, float x, float *y)
{
    if(instance == NULL || y == NULL) return;
    if(instance->Initialized == 0) return;
    if(instance->is_first)
    {
        instance->x_prev = x;
        instance->y_prev = 0;
        instance->is_first = 0;
    }
    
    instance->y_prev = instance->alpha * (instance->y_prev + x - instance->x_prev);
    instance->x_prev = x;
    *y = instance->y_prev;
}
