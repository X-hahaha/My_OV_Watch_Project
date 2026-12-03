#include "barometer.h"
#include "delay.h"
#include <math.h>

typedef struct
{
    int16_t c0, c1, c01, c11, c20, c21, c30;
    int32_t c00, c10;
}Barometer_Coef_t;

extern IIC_Bus_t SENSOR_IIC_BUS;

static Barometer_Coef_t Barometer_Coef = {0};



static Barometer_Status_t Barometer_Read_One_Reg(uint8_t Reg, uint8_t *byte)
{
    if(IIC_Read_Multi_Bytes(&SENSOR_IIC_BUS, BAROMETER_ADDRESS, Reg, byte, 1) != IIC_SUCCESS)
    {
        return Barometer_CONNECT_ERROR;
    }
    return Barometer_SUCCESS;
}
static Barometer_Status_t Barometer_Write_One_Reg(uint8_t Reg, uint8_t byte)
{
    if(IIC_Write_One_Byte(&SENSOR_IIC_BUS, BAROMETER_ADDRESS, Reg, byte) != IIC_SUCCESS)
    {
        return Barometer_CONNECT_ERROR;
    }
    return Barometer_SUCCESS;
}
static Barometer_Status_t Barometer_Read_Multi_Reg(uint8_t Reg, uint8_t* buff, uint8_t num)
{
    if(IIC_Read_Multi_Bytes(&SENSOR_IIC_BUS, BAROMETER_ADDRESS, Reg, buff, num) != IIC_SUCCESS)
    {
        return Barometer_CONNECT_ERROR;
    }
    return Barometer_SUCCESS;
}


static void Trans_Coef(uint8_t *buf, Barometer_Coef_t *coef)
{
    /*符号拓展：先左移到目标类型的的最高位再右移，这里的目标类型是int16_t*/
    coef->c0 = (int16_t)((buf[0] << 4 | buf[1] >> 4) << 4) >> 4;  //先做位拼接，得到12位校准系数，然后左移到16位顶格，再右移4位进行符号拓展和恢复
    coef->c1 = (int16_t)(((buf[1] & 0x0f) << 8 | buf[2]) << 4) >> 4;
    /* c00/c10 为 20bit 二进制补码：先用无符号 32bit 拼接，再按 bit19 显式减去 2^20 完成符号扩展，
       避免旧写法在有符号 int 上执行 20bit<<12 时，负系数左移溢出（未定义行为） */
    {
        uint32_t u20;
        u20 = ((uint32_t)buf[3] << 12) | ((uint32_t)buf[4] << 4) | ((uint32_t)buf[5] >> 4);
        coef->c00 = (u20 & 0x00080000U) ? ((int32_t)u20 - 1048576) : (int32_t)u20;
        u20 = ((uint32_t)(buf[5] & 0x0FU) << 16) | ((uint32_t)buf[6] << 8) | (uint32_t)buf[7];
        coef->c10 = (u20 & 0x00080000U) ? ((int32_t)u20 - 1048576) : (int32_t)u20;
    }
    coef->c01 = (int16_t)(buf[8] << 8 | buf[9]);
    coef->c11 = (int16_t)(buf[10] << 8 | buf[11]);
    coef->c20 = (int16_t)(buf[12] << 8 | buf[13]);
    coef->c21 = (int16_t)(buf[14] << 8 | buf[15]);
    coef->c30 = (int16_t)(buf[16] << 8 | buf[17]);
}


//写复位 读状态 读ID 读校准系数 配置压力温度测量参数
Barometer_Status_t Barometer_Init(void)
{
    uint8_t cnt = 5;
    uint8_t id = 0;
    uint8_t temp = 0;
    uint8_t coef_reg[BAROMETER_COEF_REG_NUM] = {0};

    IICBus_Port_Init(&SENSOR_IIC_BUS);  //init IIC bus

    //写复位
    if(Barometer_Write_One_Reg(BAROMETER_RESET_REG, BAROMETER_RESET_REG_VALUE) != Barometer_SUCCESS)//reset the chip
    {
        return Barometer_CONNECT_ERROR;
    }
    delay_ms(70);//wait for the chip to settle

    //读状态
    do
    {
        if(Barometer_Read_One_Reg(BAROMETER_MEAS_CFG, &temp) != Barometer_SUCCESS) return Barometer_CONNECT_ERROR;
        if((temp & (BAROMETER_COEF_RDY | BAROMETER_SENSOR_RDY)) == (BAROMETER_COEF_RDY | BAROMETER_SENSOR_RDY)) break;
        delay_ms(10);
    }while(--cnt);

    if(!cnt)
    {
        return Barometer_INIT_ERROR;
    }
    
    //读ID
    if(Barometer_Read_One_Reg(BAROMETER_ID_REG, &id) != Barometer_SUCCESS) return Barometer_CONNECT_ERROR;
    if(id != BAROMETER_CHIP_ID)
    {
        return Barometer_INIT_ERROR;
    }

    //读校准系数
    if(Barometer_Read_Multi_Reg(BAROMETER_COEF_REG, coef_reg, BAROMETER_COEF_REG_NUM) != Barometer_SUCCESS)
    {
        return Barometer_CONNECT_ERROR;
    }
    Trans_Coef(coef_reg, &Barometer_Coef);

    //配置压力温度测量参数
    if(Barometer_Write_One_Reg(BAROMETER_PRS_CFG, PM_RATE1 | PM_PRC2) != Barometer_SUCCESS) return Barometer_CONNECT_ERROR;
    if(Barometer_Write_One_Reg(BAROMETER_TMP_CFG, TMP_EXT|TMP_RATE1|TMP_PRC2) != Barometer_SUCCESS) return Barometer_CONNECT_ERROR;

    if(Barometer_Write_One_Reg(BAROMETER_MEAS_CFG, BAROMETER_MEAS_CFG_CONTINUS) != Barometer_SUCCESS) return Barometer_CONNECT_ERROR;
    if(Barometer_Write_One_Reg(BAROMETER_CFG_REG, BAROMETER_REG_DEFAULT_VALUE) != Barometer_SUCCESS) return Barometer_CONNECT_ERROR;

	if(Barometer_Read_One_Reg(BAROMETER_PRS_CFG, &temp) != Barometer_SUCCESS) return Barometer_CONNECT_ERROR;
    if(temp != (PM_RATE1 | PM_PRC2)) return Barometer_INIT_ERROR;

    if(Barometer_Read_One_Reg(BAROMETER_CFG_REG, &temp) != Barometer_SUCCESS) return Barometer_CONNECT_ERROR;
    if(temp != BAROMETER_REG_DEFAULT_VALUE) return Barometer_INIT_ERROR;
    return Barometer_SUCCESS;
}

Barometer_Status_t Barometer_Sleep(void)
{
	if(Barometer_Write_One_Reg(BAROMETER_MEAS_CFG, BAROMETER_REG_DEFAULT_VALUE) != Barometer_SUCCESS)	// standby
    {
        return Barometer_CONNECT_ERROR;
    }
    return Barometer_SUCCESS;
}

Barometer_Status_t Barometer_Wakeup(void)
{
	if(Barometer_Write_One_Reg(BAROMETER_MEAS_CFG, BAROMETER_MEAS_CFG_CONTINUS)!= Barometer_SUCCESS)
    {
        return Barometer_CONNECT_ERROR;
    }	// continuous pressure and temperature measurement
    return Barometer_SUCCESS;
}

Barometer_Status_t Barometer_GetID(uint8_t *id)
{
    if(id == NULL) return Barometer_ARGU_Error;
	if(Barometer_Read_One_Reg(BAROMETER_ID_REG, id) != Barometer_SUCCESS) return Barometer_CONNECT_ERROR;
    return Barometer_SUCCESS;
}

static Barometer_Status_t Barometer_Get_TandP_Raw(int32_t *Traw, int32_t *Praw)
{
    uint8_t buff[6] = {0};
    uint8_t srart_address, len, offset = 0;

    if(Traw == NULL && Praw == NULL)
    {
        return Barometer_ARGU_Error;
    }
    else if(Traw == NULL)
    {
        srart_address = BAROMETER_PRS_B2;
        len = 3;
    }
    else if(Praw == NULL)
    {
        srart_address = BAROMETER_TMP_B2;
        len = 3;
        offset = 3;
    }
    else
    {
        srart_address = BAROMETER_PRS_B2;
        len = 6;
    }
    
    if(Barometer_Read_Multi_Reg(srart_address, &buff[offset], len) != Barometer_SUCCESS)
    {
        return Barometer_CONNECT_ERROR;
    }
    
    if(Traw != NULL)
    {
        int32_t Traw_sr = 0;
        Traw_sr = ((int32_t)buff[3] << 16 | (int32_t)buff[4] << 8 | (int32_t)buff[5]);
        if(Traw_sr & 0x800000)
        {
            Traw_sr |= 0xff000000; //符号位拓展
        }
        *Traw = Traw_sr;
    }
    if(Praw != NULL)
    {
        int32_t Praw_sr = 0;
        Praw_sr = ((int32_t)buff[0] << 16 | (int32_t)buff[1] << 8 | (int32_t)buff[2]);
        if(Praw_sr & 0x800000)
        {
            Praw_sr |= 0xff000000; 
        }
        *Praw = Praw_sr;
    }
    return Barometer_SUCCESS;
}

Barometer_Status_t Barometer_Temperature_Calculate(float *tem)
{
    if(tem == NULL) return Barometer_ARGU_Error;
	int32_t Traw;
    float Traw_sc;
    if(Barometer_Get_TandP_Raw(&Traw, NULL) != Barometer_SUCCESS) return Barometer_CONNECT_ERROR;
	Traw_sc = Traw / KT;
	*tem = Barometer_Coef.c0 * 0.5 + Barometer_Coef.c1 * Traw_sc;
	return Barometer_SUCCESS;
}


Barometer_Status_t Barometer_Pressure_Calculate(float *press)
{
    if(press == NULL) return Barometer_ARGU_Error;
	int32_t Traw, Praw;
    float Traw_sc, Praw_sc;
	if(Barometer_Get_TandP_Raw(&Traw, &Praw) != Barometer_SUCCESS) return Barometer_CONNECT_ERROR;
    Traw_sc = (float)Traw / KT;
    Praw_sc = (float)Praw / KP;

	*press = (Barometer_Coef.c00) + Praw_sc * ((Barometer_Coef.c10) + Praw_sc * ((Barometer_Coef.c20) + Praw_sc * (Barometer_Coef.c30))) + Traw_sc * (Barometer_Coef.c01) + Traw_sc * Praw_sc * ((Barometer_Coef.c11) + Praw_sc * (Barometer_Coef.c21));
	return Barometer_SUCCESS;
}

Barometer_Status_t Barometer_Altitude_Calculate(float *altitude)
{
    if(altitude == NULL) return Barometer_ARGU_Error;
	float press;
	if(Barometer_Pressure_Calculate(&press) != Barometer_SUCCESS)
	{
		return Barometer_CONNECT_ERROR;
	}
	*altitude = 44330 * (1 - powf(press/SEA_LEVEL_PRESSURE_PA, 0.1903));
	return Barometer_SUCCESS;
}

