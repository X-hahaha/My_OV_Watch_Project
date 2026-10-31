#ifndef __BAROMETER_H
#define __BAROMETER_H

#include "iic_hal.h"
#include "main.h"

//your own settings
//see the table in the datasheet
#define KT							1572864.0		
#define KP							1572864.0
#define SEA_LEVEL_PRESSURE_PA       102400.0f

#define BAROMETER_CHIP_ID					0X10
#define BAROMETER_ADDRESS					0x76
//register map
//pressure data
#define BAROMETER_PRS_B2					0x00
#define BAROMETER_PRS_B1					0x01
#define BAROMETER_PRS_B0					0x02
//temperature data
#define BAROMETER_TMP_B2					0x03
#define BAROMETER_TMP_B1					0x04
#define BAROMETER_TMP_B0					0x05
//Config
#define BAROMETER_PRS_CFG					0x06    //压力测量配置，配置测量速率与过采样
#define BAROMETER_TMP_CFG					0x07    //温度测量配置
#define BAROMETER_MEAS_CFG				0x08      //测量模式与状态
#define BAROMETER_CFG_REG					0x09    //中断/移位/fifo/spi配置
#define BAROMETER_INT_STS					0x0A
#define BAROMETER_FIFO_STS				0x0B
#define BAROMETER_RESET_REG				0x0C    //写0x89复位+清fifo，写0x80单独清fifo

#define BAROMETER_RESET_REG_VALUE		 0x89  //
#define BAROMETER_COEF_RDY               0x80
#define BAROMETER_SENSOR_RDY             0x40
#define BAROMETER_MEAS_CFG_CONTINUS       0x07      //连续温度和压力
#define BAROMETER_REG_DEFAULT_VALUE		0x00    //默认值

//ID
#define BAROMETER_ID_REG					0x0D
//Calibration Coefficients
#define BAROMETER_COEF_REG						0x10
#define BAROMETER_COEF_REG_NUM			18


//pressure config(6:4)
#define PM_RATE1				    0x00		//1   measurements pr sec
#define PM_RATE2				    0x10		//2   measurements pr sec
#define PM_RATE3				    0x20		//4   measurements pr sec
#define PM_RATE4				    0x30		//8   measurements pr sec
#define PM_RATE5				    0x40		//16  measurements pr sec
#define PM_RATE6				    0x50		//32  measurements pr sec
#define PM_RATE7				    0x60		//64  measurements pr sec
#define PM_RATE8				    0x70		//128 measurements pr sec
//pressure config(3:0)
//oversampling rate
#define	PM_PRC1				        0x00		//single
#define	PM_PRC2				        0x01		//2   times (low power) 
#define	PM_PRC3					    0x02		//4   times 
#define	PM_PRC4					    0x03		//8   times (standard)
#define	PM_PRC5					    0x04		//16  times	(need a bit shift in CFG_CFG)
#define	PM_PRC6					    0x05		//32  times	(need a bit shift in CFG_CFG)
#define	PM_PRC7					    0x06		//64  times	(high precision)(need a bit shift in CFG_CFG)
#define	PM_PRC8					    0x07		//128 times	(need a bit shift in CFG_CFG)
//temperature config
//extrenal or internal(7)
#define TMP_EXT				        0x80        //external temperature sensor
#define TMP_INT				        0x00        //internal temperature sensor
//Temperature measurement rate(6:4)
#define TMP_RATE1				    0x00		//1   measurements pr sec
#define TMP_RATE2				    0x10		//2   measurements pr sec
#define TMP_RATE3				    0x20		//4   measurements pr sec
#define TMP_RATE4				    0x30		//8   measurements pr sec
#define TMP_RATE5				    0x40		//16  measurements pr sec
#define TMP_RATE6				    0x50		//32  measurements pr sec
#define TMP_RATE7				    0x60		//64  measurements pr sec
#define TMP_RATE8				    0x70		//128 measurements pr sec
//Temperature oversampling(3:0)
#define	TMP_PRC1				    0x00		//single
#define	TMP_PRC2				    0x01		//2   times
#define	TMP_PRC3					0x02		//4   times 
#define	TMP_PRC4					0x03		//8   times
#define	TMP_PRC5					0x04		//16  times
#define	TMP_PRC6					0x05		//32  times
#define	TMP_PRC7				    0x06		//64  times
#define	TMP_PRC8				    0x07		//128 times



typedef enum
{
    Barometer_SUCCESS = 0,
    Barometer_CONNECT_ERROR,
    Barometer_INIT_ERROR,
    Barometer_Get_Raw_Fail,
    Barometer_ARGU_Error
}Barometer_Status_t;


Barometer_Status_t Barometer_Init(void);
Barometer_Status_t Barometer_Sleep(void);
Barometer_Status_t Barometer_Wakeup(void);
Barometer_Status_t Barometer_GetID(uint8_t *id);

Barometer_Status_t Barometer_Temperature_Calculate(float *tem);
Barometer_Status_t Barometer_Pressure_Calculate(float *press);
Barometer_Status_t Barometer_Altitude_Calculate(float *altitude);

#endif
