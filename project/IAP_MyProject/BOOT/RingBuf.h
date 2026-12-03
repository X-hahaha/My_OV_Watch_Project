#ifndef __RING_BUF_H__
#define __RING_BUF_H__

#include <stdint.h>
#include <stddef.h>
typedef struct
{
    volatile uint8_t *buf;
    uint16_t size;
    uint16_t wr_idx;
    uint16_t rd_idx;
    uint16_t count;
    uint8_t Initialized;
}Ring_BufferTypeDef_t;

int8_t Ring_Buffer_Init(Ring_BufferTypeDef_t *buf_desc, volatile uint8_t *buf, uint16_t size);
int8_t Ring_Buffer_IsFull(Ring_BufferTypeDef_t *buf_desc);
int8_t Ring_Buffer_IsEmpty(Ring_BufferTypeDef_t *buf_desc);
size_t Ring_Buffer_GetRemain(Ring_BufferTypeDef_t *buf_desc);
int8_t Ring_Buffer_WriteByte(Ring_BufferTypeDef_t *buf_desc, const uint8_t *byte);
int8_t Ring_Buffer_Write(Ring_BufferTypeDef_t *buf_desc, const uint8_t *data, size_t len);
int8_t Ring_Buffer_Read(Ring_BufferTypeDef_t *buf_desc, uint8_t *buf, size_t len);
void Ring_Buffer_Clear(Ring_BufferTypeDef_t *buf_desc);


#endif
