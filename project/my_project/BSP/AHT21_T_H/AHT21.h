#ifndef __AHT21_H__
#define __AHT21_H__
#include "stdint.h"

/* ============================================================================
 * 1. I2C 从机地址
 * ==========================================================================*/
#define AHT21_I2C_ADDR              0x38U   /* 7 位地址 */
#define AHT21_ADDR_W                ((AHT21_I2C_ADDR << 1) | 0x00U)   /* 写字节地址（7 位地址 << 1 | 0） */
#define AHT21_ADDR_R                ((AHT21_I2C_ADDR << 1) | 0x01U)   /* 读字节地址（7 位地址 << 1 | 1） */
/* ============================================================================
 * 2. 命令字（写进 I2C 的第一个字节；AHT21 没有配置寄存器）
 * ==========================================================================*/
#define AHT21_CMD_READ_STATUS       AHT21_ADDR_R   /* 读状态字（发送IIC地址后读一字节即是状态） */
#define AHT21_CMD_MEASURE           0xACU   /* 触发温湿度测量，后接 2 字节参数：见下 */
/* 0xAC 的两个参数字节（手册原文：first byte 0x33, second byte 0x00） */
#define AHT21_MEASURE_ARG1          0x33U
#define AHT21_MEASURE_ARG2          0x00U

/* 手册 V1.0 未展开、但奥松 AHT20/AHT21 官方通用例程使用的命令：
 *   - 软复位 0xBA（1 字节命令，之后等待 ≥20ms）
 *   - 初始化 0xBE（后接 0x08、0x00，用于解除休眠/进入正常模式）
 *   - 校准寄存器 0x1B / 0x1C / 0x1E（手册 7.4 节指明"参考官网例程"初始化）
 * 如要使用，请以奥松官方例程为准；保守驱动可只靠下面的状态字判据进测量。 */
#define AHT21_CMD_SOFT_RESET        0xBAU   /* 软复位 */
#define AHT21_CMD_INIT              0xBEU   /* 初始化 */
#define AHT21_INIT_ARG1             0x08U
#define AHT21_INIT_ARG2             0x00U
#define AHT21_REG_CALIB1            0x1BU   /* 校准寄存器（细节见官方例程） */
#define AHT21_REG_CALIB2            0x1CU
#define AHT21_REG_CALIB3            0x1EU

/* ============================================================================
 * 3. 状态字（发 0x71 后读回的 1 字节）位定义
 * ==========================================================================*/
/* bit[7] Busy：1=设备忙（正在测量），0=空闲休眠 */
#define AHT21_STATUS_BUSY           (1U << 7)
/* bit[6:5] 保留 */
/* bit[4] 保留（注意：校准判据掩码 0x18 同时覆盖 bit4 与 bit3） */
/* bit[3] CAL Enable：1=已校准，0=未校准 */
#define AHT21_STATUS_CALIBRATED     (1U << 3)
/* bit[2:0] 保留 */

/* 上电后校准状态判据（手册 7.4 节原文）：
 *   (status & 0x18) != 0x18  → 需要执行 0x1B/0x1C/0x1E 初始化；
 *   (status & 0x18) == 0x18  → 校准就绪，可直接测量。
 * 注意：此判据只在上电时检查一次，采集过程中无需重复检查。 */
#define AHT21_STATUS_CALIB_MASK     0x08U   /* = bit4 | bit3 */
#define AHT21_STATUS_CALIB_OK       0x08U   /* 判据值 */

/* ============================================================================
 * 4. 测量数据帧格式（发 0xAC 触发后，连续读 6 字节；第 7 字节可选 CRC）
 * ==========================================================================*/
/* Byte0      : 状态字（与 0x71 读回的同格式，bit7=忙） */
/* Byte1      : 湿度高 8 位（SRH[19:12]） */
/* Byte2      : 湿度低 8 位（SRH[11:4]） */
/* Byte3      : 湿度低 4 位（SRH[3:0]） | 温度高 4 位（ST[19:16]）——拼接字节 */
/* Byte4      : 温度中 8 位（ST[15:8]） */
/* Byte5      : 温度低 8 位（ST[7:0]） */
#define AHT21_DATA_LEN              6U      /* 必读 6 字节 */
#define AHT21_DATA_LEN_WITH_CRC     7U      /* 需要 CRC 校验时读 7 字节 */

/* 从 6 字节 buf 提取 20bit 原始值（宏展开，避免函数调用开销） */
#define AHT21_SRH_FROM(buff)  ((((uint32_t)(buff)[1]) << 12) | \
                            (((uint32_t)(buff)[2]) << 4)  | \
                            (((uint32_t)(buff)[3]) >> 4))      /* 湿度原始值 SRH（20bit） */
#define AHT21_ST_FROM(buff)    ((((uint32_t)(buff)[3] & 0x0FU) << 16) | \
                            (((uint32_t)(buff)[4]) << 8)  | \
                            ((uint32_t)(buff)[5]))             /* 温度原始值 ST（20bit） */

/* CRC8（可选）：初值 0xFF，多项式 1+X4+X5+X8（即常用 CRC-8/Sensiron 风格） */
#define AHT21_CRC8_INIT             0xFFU
#define AHT21_CRC8_POLY             0x31U   /* X8+X5+X4+1，与手册 1+X4+X5+X8 对应 */

/* ============================================================================
 * 5. 换算常量（手册第 8 节公式）
 * ==========================================================================*/
/* 原始值是 20bit，满量程 = 2^20 = 1048576 */
#define AHT21_RAW_FULLSCALE         1048576.0f   /* 2^20 */

/* 相对湿度：RH[%] = SRH / 2^20 * 100 */
#define AHT21_RH_FULLSCALE              100.0f
/* 温度：T[℃] = ST / 2^20 * 200 - 50  → 量程 -50 ~ +150 ℃ */
#define AHT21_T_FULLSCALE                200.0f
#define AHT21_T_OFFSET              (-50.0f)

/* 便捷换算宏（float 版本；整型版本自行按比例缩放） */
#define AHT21_RH_FROM_RAW(srh)  (((float)(srh))  * AHT21_RH_FULLSCALE / AHT21_RAW_FULLSCALE)
#define AHT21_T_FROM_RAW(st)    (((float)(st))    * AHT21_T_FULLSCALE   / AHT21_RAW_FULLSCALE + AHT21_T_OFFSET)

/* ============================================================================
 * 6. 时序要求（手册第 7 节）
 * ==========================================================================*/
#define AHT21_T_POWERON_MS          100U    /* 上电后等待时间（SCL 高） */
#define AHT21_T_MEASURE_WAIT_MS     80U     /* 发 0xAC 后测量完成等待（也可轮询状态字 bit7=0） */




typedef enum
{
    AHT_21_SUCCESS = 0,
    AHT_21_ARGU_ERROR,
    AHT_21_CALIBRATED,
    AHT_21_CONNECT_ERROR,
    AHT_21_TIMEOUT_ERROR,
    AHT_21_CALIB_ERROR
} AHT21_Status_t;




AHT21_Status_t AHT_Read_Status(uint8_t *status);
AHT21_Status_t AHT_Reset(void);
AHT21_Status_t AHT_Init(void);
AHT21_Status_t AHT_Is_Cal(void);
AHT21_Status_t AHT_Read_Tem_Hum(float *humi, float *temp);
AHT21_Status_t AHT_LaunchMeasure(void);
AHT21_Status_t AHT_GetValue(float *humi, float *temp);


#endif
