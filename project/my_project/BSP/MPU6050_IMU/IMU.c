#include "IMU.h"
#include "main.h"
#include "iic_hal.h"
#include "inv_mpu.h"
#include "inv_mpu_dmp_motion_driver.h"
#include "math.h"
IIC_Bus_t IMU_IIC_Bus = 
{
    .IIC_SCL_PIN = SENSOR_SCL_Pin,
    .IIC_SDA_PIN = SENSOR_SDA_Pin,
    .IIC_SCL_PORT = SENSOR_SCL_GPIO_Port,
    .IIC_SDA_PORT = SENSOR_SDA_GPIO_Port,
};



IMU_Status_t IMU_Write_Len(uint8_t addr,uint8_t reg, uint8_t len, uint8_t *buf)
{
    if(IIC_Write_Multi_Bytes(&IMU_IIC_Bus, addr, reg, buf, len) != IIC_SUCCESS)
    {
        return IMU_CONNECT_ERROR;
    }
    return IMU_SUCCESS;
}


IMU_Status_t IMU_Read_Len(uint8_t addr,uint8_t reg, uint8_t len, uint8_t *buf)
{
    if(IIC_Read_Multi_Bytes(&IMU_IIC_Bus, addr, reg, buf, len) != IIC_SUCCESS)
    {
        return IMU_CONNECT_ERROR;
    }
    return IMU_SUCCESS;
}

IMU_Status_t IMU_Get_ID(uint8_t *id)
{
    if(id == NULL) return IMU_ARGU_ERROR;
    if(IMU_Read_Len(IMU_ADDR, IMU_WHO_AM_I_REG, 1, id) != IMU_SUCCESS) return IMU_CONNECT_ERROR;
    return IMU_SUCCESS;
}

static IMU_Status_t IMU_Get_Accelerometer(uint16_t *A_x,uint16_t *A_y,uint16_t *A_z)
{
    uint8_t buf[6];

    if(IMU_Read_Len(IMU_ADDR, IMU_ACCEL_XOUTH_REG, 6, buf) != IMU_SUCCESS) return IMU_CONNECT_ERROR;
    else
    {
        if(A_x != NULL) *A_x = ((uint16_t)buf[0] << 8) | buf[1];
        if(A_y != NULL) *A_y = ((uint16_t)buf[2] << 8) | buf[3];
        if(A_z != NULL) *A_z = ((uint16_t)buf[4] << 8) | buf[5];
    }
    return IMU_SUCCESS;
}

static void IMU_Calculate_Pitch_Roll(uint16_t A_x, uint16_t A_y, uint16_t A_z, float *pitch, float *roll)
{
    if(pitch != NULL) *pitch = atan2f(A_y, sqrt(A_x * A_x + A_y * A_y + A_z * A_z));
    if(roll != NULL) *roll  = atan2f(A_y, A_z);
}  

IMU_Status_t IMU_Get_Pitch_Roll(float *pitch, float *roll)
{
    uint16_t A_x, A_y, A_z;

    if(IMU_Get_Accelerometer(&A_x, &A_y, &A_z) != IMU_SUCCESS) return IMU_CONNECT_ERROR;

    IMU_Calculate_Pitch_Roll(A_x, A_y, A_z, pitch, roll);
    return IMU_SUCCESS;
}

IMU_Status_t IMU_Get_Steps(uint32_t *STEPS)
{
    if(STEPS == NULL) return IMU_ARGU_ERROR;
    if(dmp_get_pedometer_step_count(STEPS) != 0) return IMU_CONNECT_ERROR;
    return IMU_SUCCESS;
}

uint8_t IMU_isHorizontal(void)
{
	float roll, pitch;
	if(IMU_Get_Pitch_Roll(&pitch, &roll) != IMU_SUCCESS) return IMU_CONNECT_ERROR;
	if(roll <= 0.50 && roll >= -0.50 && pitch <= 0.50 && pitch >= -0.50)
	{
        return 1;
    }
	return 0;
}

IMU_Status_t IMU_Set_Steps(uint32_t count)
{

    if(dmp_set_pedometer_step_count(count) != 0) return IMU_CONNECT_ERROR;
    return IMU_SUCCESS;
}

IMU_Status_t IMU_Init(void)
{

    uint8_t id;

    IIC_Init(&IMU_IIC_Bus);
    
    if(IMU_Get_ID(&id) != IMU_SUCCESS) return IMU_CONNECT_ERROR;
    if(id != IMU_ADDR) return IMU_INIT_ERROR;

    if(mpu_init() != 0) return IMU_INIT_ERROR;// 初始化MPU6050

    if(mpu_set_sensors(INV_XYZ_ACCEL) != 0) return IMU_INIT_ERROR;// 使能加速度计

    if(mpu_configure_fifo(INV_XYZ_ACCEL) != 0) return IMU_INIT_ERROR;// 配置FIFO

    if(mpu_set_sample_rate(IMU_DEFAULT_SAMPLE_RATE_HZ) != 0) return IMU_INIT_ERROR;// 设置采样率

    if(dmp_load_motion_driver_firmware() != 0) return IMU_INIT_ERROR;// 加载DMP运动驱动固件

    if(dmp_enable_feature(0) != 0) return IMU_INIT_ERROR;// 使能DMP特征 //不使用fifo，只需要计步数据即可
    
    if(dmp_set_fifo_rate(IMU_DEFAULT_FIFO_WRITE_RATE) != 0) return IMU_INIT_ERROR;// 设置dmp写入FIFO速率，要小于200Hz，因为dmp模式的采样率固定为200Hz
    
    if(mpu_set_dmp_state(1) != 0) return IMU_INIT_ERROR;// 使能DMP
    
    return IMU_SUCCESS;
}





