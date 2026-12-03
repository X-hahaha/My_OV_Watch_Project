#include "IMU.h"
#include "main.h"
#include "iic_hal.h"
#include "inv_mpu.h"
#include "inv_mpu_dmp_motion_driver.h"
#include "math.h"
#include "delay.h"

extern IIC_Bus_t SENSOR_IIC_BUS;


/* 加速度计软件零偏（仅 RAM 保存，掉电丢失）；初值 0 表示未校准，读取时不做补偿 */
static int32_t s_accel_off_x = 0;
static int32_t s_accel_off_y = 0;
static int32_t s_accel_off_z = 0;



IMU_Status_t IMU_Write_Len(uint8_t addr,uint8_t reg, uint8_t len, uint8_t *buf)
{
    if(IIC_Write_Multi_Bytes(&SENSOR_IIC_BUS, addr, reg, buf, len) != IIC_SUCCESS)
    {
        return IMU_CONNECT_ERROR;
    }
    return IMU_SUCCESS;
}


IMU_Status_t IMU_Read_Len(uint8_t addr,uint8_t reg, uint8_t len, uint8_t *buf)
{
    if(IIC_Read_Multi_Bytes(&SENSOR_IIC_BUS, addr, reg, buf, len) != IIC_SUCCESS)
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

/**
 * @brief  读取加速度计原始寄存器值（不扣减 RAM 零偏），供校准采样与底层调试使用
 * @param  A_x/A_y/A_z [out] : 三轴原始 int16 读数，不需要的轴可传 NULL
 * @retval IMU_SUCCESS 成功；IMU_CONNECT_ERROR I2C 读取失败
 */
IMU_Status_t IMU_Get_Accelerometer_Raw(int16_t *A_x,int16_t *A_y,int16_t *A_z)
{
    uint8_t buf[6];

    if(IMU_Read_Len(IMU_ADDR, IMU_ACCEL_XOUTH_REG, 6, buf) != IMU_SUCCESS) return IMU_CONNECT_ERROR;

    if(A_x != NULL) *A_x = (int16_t)((buf[0] << 8) | buf[1]);
    if(A_y != NULL) *A_y = (int16_t)((buf[2] << 8) | buf[3]);
    if(A_z != NULL) *A_z = (int16_t)((buf[4] << 8) | buf[5]);

    return IMU_SUCCESS;
}

/**
 * @brief  读取加速度计（返回扣减 RAM 零偏后的校准值）；未校准时零偏为 0，结果等同原始值
 * @param  A_x/A_y/A_z [out] : 三轴 int16 读数，不需要的轴可传 NULL
 * @retval IMU_SUCCESS 成功；IMU_CONNECT_ERROR I2C 读取失败
 */
IMU_Status_t IMU_Get_Accelerometer(int16_t *A_x,int16_t *A_y,int16_t *A_z)
{
    int16_t raw_x = 0, raw_y = 0, raw_z = 0;
    IMU_Status_t ret = IMU_Get_Accelerometer_Raw(&raw_x, &raw_y, &raw_z);
    if(ret != IMU_SUCCESS) return ret;

    if(A_x != NULL) *A_x = (int16_t)((int32_t)raw_x - s_accel_off_x);
    if(A_y != NULL) *A_y = (int16_t)((int32_t)raw_y - s_accel_off_y);
    if(A_z != NULL) *A_z = (int16_t)((int32_t)raw_z - s_accel_off_z);

    return IMU_SUCCESS;
}

/**
 * @brief  由一组加速度值解算静态俯仰/横滚角（仅适用静止或低动态场合）
 * @param  A_x,A_y,A_z : 加速度计读数（原始值或补偿后值均可，需与显示口径一致；机体系，水平 +Z 朝天时 Az≈+1g）
 * @param  pitch [out] : 俯仰角，单位弧度（绕 Y 轴），pitch = atan2f(-Ax, sqrtf(Ay^2+Az^2))
 * @param  roll  [out] : 横滚角，单位弧度（绕 X 轴），roll  = atan2f( Ay, Az)
 * @note   与 roll=atan2f(Ay,Az) 配套的 ENU/ZYX 欧拉约定，pitch 分子为 -Ax；倒装水平时
 *         Az≈-g，roll≈±180°、pitch≈0 属于正常欧拉角结果而非错误。全程 float 运算，
 *         避免 int16 先整型相乘再求和的溢出风险。函数公开以便 HW 层在一次采样上复用。
 */
void IMU_Calculate_Pitch_Roll(int16_t A_x, int16_t A_y, int16_t A_z, float *pitch, float *roll)
{
    float fax = (float)A_x;
    float fay = (float)A_y;
    float faz = (float)A_z;

    if(pitch != NULL) *pitch = atan2f(-fax, sqrtf(fay * fay + faz * faz));
    if(roll  != NULL) *roll  = atan2f(fay, faz);
}

IMU_Status_t IMU_Get_Pitch_Roll(float *pitch, float *roll)
{
    int16_t A_x, A_y, A_z;

    if(IMU_Get_Accelerometer(&A_x, &A_y, &A_z) != IMU_SUCCESS) return IMU_CONNECT_ERROR;

    IMU_Calculate_Pitch_Roll(A_x, A_y, A_z, pitch, roll);
    return IMU_SUCCESS;
}

/**
 * @brief  单面水平快速校准加速度计零偏（结果只存 RAM，掉电丢失）
 * @param  samples : 采样次数，传 0 使用默认 IMU_ACCEL_CAL_SAMPLES；每次读取间隔约 5ms
 * @param  off_x/off_y/off_z [out] : 可选，输出本次生效的零偏（LSB），不需要传 NULL
 * @retval IMU_SUCCESS 校准成功并已写入零偏；
 *         IMU_CONNECT_ERROR 成功样本不足一半（通信异常），未修改旧零偏；
 *         IMU_CAL_ORIENT_ERROR 姿态不满足（需印字面朝上、大致水平静止），未修改旧零偏
 * @note   算法（单面一点法）：水平静止时 X/Y 真实分量为 0，其采样均值直接作为零偏；
 *         Z 轴真实比力为 +1g，故 z 零偏 = Z 均值 - IMU_ACCEL_G_1G_LSB(±2gFs 标称 16384LSB)。
 *         该方法不分离 Z 轴增益误差，芯片实测灵敏度偏差会留下少量 Z 残差，属预期；
 *         如需增益/倒装不对称误差分离，后续考虑升级为正反两点或六面校准。
 *         本函数为阻塞采样（约 0.5s），必须在传感器任务上下文调用。
 */
IMU_Status_t IMU_Calibrate_Accel_Level(uint16_t samples, int32_t *off_x, int32_t *off_y, int32_t *off_z)
{
    int32_t sum_x = 0, sum_y = 0, sum_z = 0;
    int32_t mean_x, mean_y, mean_z;
    uint16_t i, ok = 0;

    if(samples == 0U)
    {
        samples = IMU_ACCEL_CAL_SAMPLES;
    }

    /* 累加原始读数：int32 容量充足（100×32767≈3.3e6），负读数直接带符号累加 */
    for(i = 0; i < samples; i++)
    {
        int16_t rx = 0, ry = 0, rz = 0;

        if(IMU_Get_Accelerometer_Raw(&rx, &ry, &rz) == IMU_SUCCESS)
        {
            sum_x += (int32_t)rx;
            sum_y += (int32_t)ry;
            sum_z += (int32_t)rz;
            ok++;
        }
        delay_ms(5);
    }

    /* 有效样本不足一半，判定通信异常，保留原零偏 */
    if(ok < (uint16_t)(samples / 2U))
    {
        return IMU_CONNECT_ERROR;
    }

    mean_x = sum_x / (int32_t)ok;
    mean_y = sum_y / (int32_t)ok;
    mean_z = sum_z / (int32_t)ok;

    /* 姿态门限：Z 均值必须明显为正（+Z 朝天），且 X/Y 绝对值均小于约 0.5g（倾斜<30°），
       防止倒装、竖放或明显倾斜时误把 1g 分量当成零偏写入 */
    if((mean_z <= IMU_ACCEL_CAL_LEVEL_LSB) ||
       (mean_x >=  IMU_ACCEL_CAL_LEVEL_LSB) || (mean_x <= -IMU_ACCEL_CAL_LEVEL_LSB) ||
       (mean_y >=  IMU_ACCEL_CAL_LEVEL_LSB) || (mean_y <= -IMU_ACCEL_CAL_LEVEL_LSB))
    {
        return IMU_CAL_ORIENT_ERROR;
    }

    /* 门限通过，一次性提交 RAM 零偏 */
    s_accel_off_x = mean_x;
    s_accel_off_y = mean_y;
    s_accel_off_z = mean_z - IMU_ACCEL_G_1G_LSB;

    if(off_x != NULL) *off_x = s_accel_off_x;
    if(off_y != NULL) *off_y = s_accel_off_y;
    if(off_z != NULL) *off_z = s_accel_off_z;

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


IMU_Status_t IMU_EnterLpSleepMode(unsigned short rate)
{
    uint8_t ret = 1;
    ret = mpu_set_dmp_state(0);// 关闭DMP
    uint8_t MOT_THR = IMU_MOT_THR;
    uint8_t MOT_DUR = IMU_MOT_DUR;
    uint8_t INT_ENABLE = 0x40;
    ret = mpu_lp_accel_mode(rate);//配置采样间隔
    ret = IMU_Write_Len(IMU_ADDR, IMU_MOT_THR_REG, 1, &MOT_THR);//配置运动阈值
    ret = IMU_Write_Len(IMU_ADDR, IMU_MOT_DUR_REG, 1, &MOT_DUR);//配置运动持续
    ret = IMU_Write_Len(IMU_ADDR, IMU_INT_ENABLE_REG, 1, &INT_ENABLE);//配置运动中断使能
    if(!ret) return IMU_SUCCESS;
    else return IMU_CONNECT_ERROR;
}

IMU_Status_t IMU_ExitLpSleepMode(void)
{
    uint8_t ret = 1;
    ret = mpu_lp_accel_mode(0);//关闭低功耗模式
    ret = dmp_enable_feature(0);
    ret = dmp_set_fifo_rate(IMU_DEFAULT_FIFO_WRITE_RATE);
    ret = mpu_set_dmp_state(1);//重开dmp
    if(!ret) return IMU_SUCCESS;
    else return IMU_CONNECT_ERROR;
}


IMU_Status_t IMU_Set_Steps(uint32_t count)
{

    if(dmp_set_pedometer_step_count(count) != 0) return IMU_CONNECT_ERROR;
    return IMU_SUCCESS;
}

IMU_Status_t IMU_Init(void)
{

    uint8_t id;

    IICBus_Port_Init(&SENSOR_IIC_BUS);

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
