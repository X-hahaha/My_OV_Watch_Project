#ifndef __IMU_H__
#define __IMU_H__

#include "iic_hal.h"

#define IMU_DEFAULT_SAMPLE_RATE_HZ 100 // 默认采样率为100Hz
#define IMU_DEFAULT_FIFO_WRITE_RATE 100 // 默认FIFO写入速率100Hz
#define IMU_ADDR 0x68 // IMU6050地址
#define IMU_WHO_AM_I_REG 0x75
#define IMU_ACCEL_XOUTH_REG		0X3B	//加速度值, X轴高8位寄存器
#define IMU_ACCEL_XOUTL_REG		0X3C	//加速度值, X轴低8位寄存器
#define IMU_ACCEL_YOUTH_REG		0X3D	//加速度值, Y轴高8位寄存器
#define IMU_ACCEL_YOUTL_REG		0X3E	//加速度值, Y轴低8位寄存器
#define IMU_ACCEL_ZOUTH_REG		0X3F	//加速度值, Z轴高8位寄存器
#define IMU_ACCEL_ZOUTL_REG		0X40	//加速度值, Z轴低8位寄存器

typedef enum
{
    IMU_SUCCESS = 0,
    IMU_CONNECT_ERROR,
    IMU_ARGU_ERROR,
    IMU_INIT_ERROR
} IMU_Status_t;


IMU_Status_t IMU_Write_Len(uint8_t addr,uint8_t reg, uint8_t len, uint8_t *buf);
IMU_Status_t IMU_Read_Len(uint8_t addr,uint8_t reg, uint8_t len, uint8_t *buf);
IMU_Status_t IMU_Get_ID(uint8_t *id);
IMU_Status_t IMU_Get_Pitch_Roll(float *pitch, float *roll);
IMU_Status_t IMU_Get_Steps(uint32_t *STEPS);
IMU_Status_t IMU_Set_Steps(uint32_t count);
uint8_t IMU_isHorizontal(void);
IMU_Status_t IMU_Init(void);



#endif
