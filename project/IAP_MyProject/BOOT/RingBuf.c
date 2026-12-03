#include "RingBuf.h"

/**
 * @brief 初始化环形缓冲区
 * 
 * @param buf_desc 环形缓冲区描述符指针
 * @param buf 环形缓冲区缓冲区指针
 * @param size 环形缓冲区缓冲区大小
 * @return int8_t 0 成功 -1 失败
 */
int8_t Ring_Buffer_Init(Ring_BufferTypeDef_t *buf_desc, volatile uint8_t *buf, uint16_t size)
{
    if(buf_desc == NULL || buf == NULL || !size) return -1;

    buf_desc->buf = buf;
    buf_desc->size = size;
    buf_desc->wr_idx = 0;
    buf_desc->rd_idx = 0;
    buf_desc->count = 0;
    buf_desc->Initialized = 1;
    return 0;
}
/**
 * @brief 检查环形缓冲区是否已满
 * 
 * @param buf_desc 环形缓冲区描述符指针
 * @return int8_t 1 已满 0 未满 -1 错误
 */
int8_t Ring_Buffer_IsFull(Ring_BufferTypeDef_t *buf_desc)
{
    if(buf_desc == NULL) return -1;
    return buf_desc->count == buf_desc->size;
}
/**
 * @brief 检查环形缓冲区是否为空
 * 
 * @param buf_desc 环形缓冲区描述符指针
 * @return int8_t 1 空 0 不为空 -1 错误
 */
int8_t Ring_Buffer_IsEmpty(Ring_BufferTypeDef_t *buf_desc)
{
    if(buf_desc == NULL) return -1;
    return buf_desc->count == 0;
}
/**
 * @brief 获取环形缓冲区剩余空间
 * 
 * @param buf_desc 环形缓冲区描述符指针
 * @return size_t 剩余空间，-1 错误  
 */
size_t Ring_Buffer_GetRemain(Ring_BufferTypeDef_t *buf_desc)
{
    if(buf_desc == NULL) return -1;
    return buf_desc->size - buf_desc->count;
}


/**
 * @brief 写入一个字节到环形缓冲区
 * 
 * @param buf_desc 环形缓冲区描述符指针
 * @param byte 要写入的字节指针
 * @return int8_t 0 成功 -1 失败
 */
int8_t Ring_Buffer_WriteByte(Ring_BufferTypeDef_t *buf_desc, const uint8_t *byte)
{
    if(buf_desc == NULL || byte == NULL) return -1;
    if(Ring_Buffer_IsFull(buf_desc)) return -1;
    buf_desc->buf[buf_desc->wr_idx ++] = *byte;
    buf_desc->wr_idx %= buf_desc->size;
    buf_desc->count ++; 
    return 0;
}
/**
 * @brief 写多字节到环形缓冲区
 * 
 * @param buf_desc 环形缓冲区描述符指针
 * @param data 要写入的字节指针
 * @param len 要写入的字节数
 * @return int8_t 0 成功 -1 失败
 */
int8_t Ring_Buffer_Write(Ring_BufferTypeDef_t *buf_desc, const uint8_t *data, size_t len)
{
    if(buf_desc == NULL || data == NULL || !len) return -1;
    if(len > Ring_Buffer_GetRemain(buf_desc)) return -1;

    for(size_t i = 0; i < len; i++)
    {
        if(Ring_Buffer_WriteByte(buf_desc, &data[i])) return -1;
    }
    return 0;
}
/**
 * @brief 从环形缓冲区读取多字节
 * 
 * @param buf_desc 环形缓冲区描述符指针
 * @param buf 存储区指针，可以为NULL，此时为空读
 * @param len 要读取的字节数    
 * @return int8_t 0 成功 -1 失败
 */
int8_t Ring_Buffer_Read(Ring_BufferTypeDef_t *buf_desc, uint8_t *buf, size_t len)
{
    if(buf_desc == NULL || !len) return -1;

    if(buf_desc->count < len) return -1;

    for(size_t i = 0; i < len; i++)
    {
        if(buf != NULL) buf[i] = buf_desc->buf[buf_desc->rd_idx];
        buf_desc->rd_idx ++;
        buf_desc->rd_idx %= buf_desc->size;
    }
    buf_desc->count -= len;
    return 0;   
}
/**
 * @brief 清空环形缓冲区
 * 
 * @param buf_desc 环形缓冲区描述符指针
 */
void Ring_Buffer_Clear(Ring_BufferTypeDef_t *buf_desc)
{
    if(buf_desc == NULL) return;
    buf_desc->wr_idx = 0;
    buf_desc->rd_idx = 0;
    buf_desc->count = 0;
}














