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

#define IMU_MOT_THR_REG             0x1F // 运动阈值寄存器地址
#define IMU_MOT_DUR_REG             0x20 // 运动持续寄存器地址
#define IMU_INT_ENABLE_REG          0x38 // 中断使能寄存器地址


#define IMU_MOT_THR 50 // 运动阈值50mg
#define IMU_MOT_DUR 1 // 运动持续1ms

/* ===== 加速度计 RAM 校准（单面水平快速校准，校准值只存 RAM，掉电丢失） ===== */
#define IMU_ACCEL_G_1G_LSB        16384   /* ±2g 量程灵敏度：理想 1g 对应 16384 LSB */
#define IMU_ACCEL_CAL_SAMPLES     100U    /* 单次校准采样次数（每次间隔约 5ms，总耗时约 0.5s） */
#define IMU_ACCEL_CAL_LEVEL_LSB   8192    /* 水平/方向门限≈0.5g：要求 |Ax|、|Ay| < 该值，且 Z 均值 > 该值（+Z 朝天） */


typedef enum
{
    IMU_SUCCESS = 0,
    IMU_CONNECT_ERROR,
    IMU_ARGU_ERROR,
    IMU_INIT_ERROR,
    IMU_CAL_ORIENT_ERROR    /*!< 校准姿态不满足：需 MPU 印字面朝上、板子大致水平静止 */
} IMU_Status_t;


IMU_Status_t IMU_Write_Len(uint8_t addr,uint8_t reg, uint8_t len, uint8_t *buf);
IMU_Status_t IMU_Read_Len(uint8_t addr,uint8_t reg, uint8_t len, uint8_t *buf);
IMU_Status_t IMU_Get_ID(uint8_t *id);
IMU_Status_t IMU_Get_Pitch_Roll(float *pitch, float *roll);
IMU_Status_t IMU_Get_Steps(uint32_t *STEPS);
IMU_Status_t IMU_Set_Steps(uint32_t count);
uint8_t IMU_isHorizontal(void);
IMU_Status_t IMU_Init(void);
IMU_Status_t IMU_EnterLpSleepMode(unsigned short rate);
IMU_Status_t IMU_ExitLpSleepMode(void);
IMU_Status_t IMU_Get_Accelerometer(int16_t *A_x,int16_t *A_y,int16_t *A_z);

/* 读取未经零偏补偿的原始加速度（校准采样/调试显示用） */
IMU_Status_t IMU_Get_Accelerometer_Raw(int16_t *A_x,int16_t *A_y,int16_t *A_z);
/* 单面水平快速校准：阻塞采样并写入 RAM 零偏；off_x/off_y/off_z 为可选输出，不需要传 NULL */
IMU_Status_t IMU_Calibrate_Accel_Level(uint16_t samples, int32_t *off_x, int32_t *off_y, int32_t *off_z);
void IMU_Calculate_Pitch_Roll(int16_t A_x, int16_t A_y, int16_t A_z, float *pitch, float *roll);


#endif
