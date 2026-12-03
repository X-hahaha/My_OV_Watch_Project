#include "compass.h"
#include "iic_hal.h"
#include "main.h"
#include "math.h"
extern IIC_Bus_t SENSOR_IIC_BUS;

static Compass_Status_t Compass_ACC_Write_One_Reg(uint8_t RegAddr,uint8_t Data)
{
    if(IIC_Write_One_Byte(&SENSOR_IIC_BUS, COMPASS_ACC_I2C_ADDR, RegAddr, Data) != IIC_SUCCESS)
    {
        return COMPASS_CONNECT_ERROR;
    }
    return COMPASS_SUCCESS;
}

static Compass_Status_t Compass_MAG_Write_One_Reg(uint8_t RegAddr,uint8_t Data)
{
    if(IIC_Write_One_Byte(&SENSOR_IIC_BUS, COMPASS_MAG_I2C_ADDR, RegAddr, Data) != IIC_SUCCESS)
    {
        return COMPASS_CONNECT_ERROR;
    }
    return COMPASS_SUCCESS;
}

static Compass_Status_t Compass_ACC_read_Reg(uint8_t RegAddr, uint8_t* buff, uint8_t num)
{
    if(buff == NULL || num == 0) return COMPASS_ARGU_ERROR;

    if(num == 1)
    {
        if(IIC_Read_Multi_Bytes(&SENSOR_IIC_BUS, COMPASS_ACC_I2C_ADDR, RegAddr, buff, 1) != IIC_SUCCESS)
        {
            return COMPASS_CONNECT_ERROR;
        }
    }
    else
    {
        if(IIC_Read_Multi_Bytes(&SENSOR_IIC_BUS, COMPASS_ACC_I2C_ADDR, RegAddr | 0x80, buff, num) != IIC_SUCCESS)  //&0x80：加速度计寄存器地址最高位为1时加速度计读指针才会自动加1
        {
            return COMPASS_CONNECT_ERROR;
        }
    }

    return COMPASS_SUCCESS;
}
static Compass_Status_t Compass_MAG_read_Reg(uint8_t RegAddr, uint8_t* buff, uint8_t num)
{
    if(buff == NULL || num == 0) return COMPASS_ARGU_ERROR;
    if(IIC_Read_Multi_Bytes(&SENSOR_IIC_BUS, COMPASS_MAG_I2C_ADDR, RegAddr, buff, num) != IIC_SUCCESS)
    {
        return COMPASS_CONNECT_ERROR;
    }
    return COMPASS_SUCCESS;
}



//IIC总线初始化 设置量程 设置更新速率 
Compass_Status_t Compass_Init(void)
{
    uint8_t retry = 0;
    uint8_t tem = 0;

    IICBus_Port_Init(&SENSOR_IIC_BUS);

    for(retry = 0; retry < 3; retry++)
    {
        if(Compass_ACC_Write_One_Reg(COMPASS_REG_CTRL1_A, COMPASS_ACC_CFG1_10HZ) != COMPASS_SUCCESS) return COMPASS_CONNECT_ERROR; //设置加速度计的刷新速率
        delay_ms(1);

        if(Compass_ACC_Write_One_Reg(COMPASS_REG_CTRL4_A, COMPASS_ACC_CFG4_4G_BDU_HR) != COMPASS_SUCCESS) return COMPASS_CONNECT_ERROR; //设置加速度计的量程
        delay_ms(1);
        
        if(Compass_ACC_read_Reg(COMPASS_REG_CTRL1_A, &tem, 1) != COMPASS_SUCCESS) return COMPASS_CONNECT_ERROR; //回读判断是否写入成功 
        
        if(tem != COMPASS_ACC_CFG1_10HZ)
        {
            delay_ms(10);
        }
        else
        {
            break;
        }
    }
    if(retry == 3)
    {
        return COMPASS_TIMEOUT_ERROR;
    }

    delay_ms(1);

    for(retry = 0; retry < 3; retry++)
    {
        if(Compass_MAG_Write_One_Reg(COMPASS_REG_CRA_REG_M, COMPASS_MAG_CFG_CRA_15HZ_TEMP) != COMPASS_SUCCESS) return COMPASS_CONNECT_ERROR; //设置磁力计刷新速率并使能温度传感器(TEMP_EN=1)
        delay_ms(1);

        if(Compass_MAG_Write_One_Reg(COMPASS_REG_CRB_REG_M, COMPASS_MAG_CFG_CRB_13G) != COMPASS_SUCCESS) return COMPASS_CONNECT_ERROR; //设置磁力计的量程
        delay_ms(1);

        if(Compass_MAG_Write_One_Reg(COMPASS_REG_MR_REG_M, COMPASS_MAG_CFG_MR_CONT) != COMPASS_SUCCESS) return COMPASS_CONNECT_ERROR; //设置磁力计的模式
        delay_ms(1);
        
        if(Compass_MAG_read_Reg(COMPASS_REG_CRA_REG_M, &tem, 1) != COMPASS_SUCCESS) return COMPASS_CONNECT_ERROR; //判断是否写入成功 
        if(tem != COMPASS_MAG_CFG_CRA_15HZ_TEMP)
        {
            delay_ms(10);
        }
        else
        {
            break;
        }
    }
    if(retry == 3)
    {
        return COMPASS_TIMEOUT_ERROR;
    }
    return COMPASS_SUCCESS;
}


Compass_Status_t Compass_Sleep(void)
{
	if(Compass_MAG_Write_One_Reg(COMPASS_REG_MR_REG_M, COMPASS_MAG_MD_SLEEP_ALT) != COMPASS_SUCCESS) return COMPASS_CONNECT_ERROR;
	if(Compass_ACC_Write_One_Reg(COMPASS_REG_CTRL1_A, COMPASS_CTRL1_RESET) != COMPASS_SUCCESS) return COMPASS_CONNECT_ERROR;
    return COMPASS_SUCCESS;
}

Compass_Status_t Compass_Wakeup(void)
{
	if(Compass_MAG_Write_One_Reg(COMPASS_REG_MR_REG_M, COMPASS_MAG_MD_CONTINUOUS) != COMPASS_SUCCESS) return COMPASS_CONNECT_ERROR;
	if(Compass_ACC_Write_One_Reg(COMPASS_REG_CTRL1_A, COMPASS_ACC_CFG1_10HZ) != COMPASS_SUCCESS) return COMPASS_CONNECT_ERROR;
    return COMPASS_SUCCESS;
}


static Compass_Status_t  Compass_Read_Accel(int16_t *A_x, int16_t *A_y, int16_t *A_z)
{
    uint8_t buff[6];
    if(A_x == NULL || A_y == NULL || A_z == NULL) return COMPASS_ARGU_ERROR;
    if(Compass_ACC_read_Reg(COMPASS_REG_OUT_X_L_A, buff, 6) != COMPASS_SUCCESS) return COMPASS_CONNECT_ERROR;
    *A_x = (buff[1] << 8) | buff[0]; //加速度计小端模式，低地址存的是低位
    *A_y = (buff[3] << 8) | buff[2];
    *A_z = (buff[5] << 8) | buff[4];
    return COMPASS_SUCCESS;
}

Compass_Status_t Compass_Get_Accelerometer(int16_t *A_x, int16_t *A_y, int16_t *A_z)
{
    return Compass_Read_Accel(A_x, A_y, A_z);
}


static Compass_Status_t  Compass_Read_Mag(int16_t *M_x, int16_t *M_y, int16_t *M_z)
{
    uint8_t buff[6];
    if(M_x == NULL || M_y == NULL || M_z == NULL) return COMPASS_ARGU_ERROR;
    if(Compass_MAG_read_Reg(COMPASS_REG_OUT_X_H_M, buff, 6) != COMPASS_SUCCESS) return COMPASS_CONNECT_ERROR;
    *M_x = (buff[0] << 8) | buff[1]; //磁力计大端模式，低地址存的是高位
    *M_z = (buff[2] << 8) | buff[3];
    *M_y = (buff[4] << 8) | buff[5];
    return COMPASS_SUCCESS;
}


Compass_Status_t Compass_Read_Temp(int16_t *temp)
{
    uint8_t buff[2];
    int16_t raw;
    if(temp == NULL) return COMPASS_ARGU_ERROR;
    if(Compass_MAG_read_Reg(COMPASS_REG_TEMP_OUT_H_M, buff, 2) != COMPASS_SUCCESS) return COMPASS_CONNECT_ERROR;
    /* 温度为 12bit 二进制补码、左对齐存放：先按大端拼成 16bit，再算术右移 4 位完成符号扩展 */
    raw = (int16_t)(((uint16_t)buff[0] << 8) | buff[1]);
    raw >>= 4;
    /* 手册规定 8 LSB/℃，这里换算成整数摄氏度输出 */
    *temp = (int16_t)(raw / 8);
    return COMPASS_SUCCESS;
}

void Compass_Calculate_Pitch_Roll(int16_t A_x, int16_t A_y, int16_t A_z, float *pitch, float *roll)
{
    float ax, ay, az;
    ax = (float)A_x; ay = (float)A_y; az = (float)A_z;
    if(pitch != NULL) *pitch = atan2f(-ax, sqrtf(ay * ay + az * az ));
    if(roll != NULL) *roll  = atan2f(ay, az);
}  

float Compass_Calculate_Yaw(int16_t M_x, int16_t M_y, int16_t M_z, float pitch, float roll)
{
    float M_xh = M_x * cosf(pitch) + M_z *sinf(pitch);
    float M_yh = M_x * sinf(roll) * sin(pitch) 
                + M_y * cosf(roll) 
                - M_z * sinf(roll) * cosf(pitch);
    return atan2f(M_yh, M_xh);
}


Compass_Status_t Compass_Get_Euler_Angles(float *pitch, float *roll, float *yaw)
{
    int16_t A_x, A_y, A_z;
    int16_t M_x, M_y, M_z;
    float Pitch, Roll, Yaw;

    if(pitch == NULL && roll == NULL && yaw == NULL) return COMPASS_ARGU_ERROR;
    if(Compass_Read_Accel(&A_x, &A_y, &A_z) != COMPASS_SUCCESS) return COMPASS_CONNECT_ERROR;
    if(Compass_Read_Mag(&M_x, &M_y, &M_z) != COMPASS_SUCCESS) return COMPASS_CONNECT_ERROR;

    Compass_Calculate_Pitch_Roll(A_x, A_y, A_z, &Pitch, &Roll);
    Yaw = Compass_Calculate_Yaw(M_x, M_y, M_z, Pitch, Roll);
    if(pitch != NULL) *pitch = Pitch;
    if(roll != NULL) *roll = Roll;
    if(yaw != NULL) *yaw = Yaw;
    return COMPASS_SUCCESS;
}





