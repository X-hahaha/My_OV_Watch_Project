#ifndef __HEART_RATE_H__
#define __HEART_RATE_H__
#include "stdint.h"

/* ============================================================================
 * 1. I2C 从机地址
 * ==========================================================================*/
#define HeartRate_I2C_ADDR             0x24U   /* 7 位地址 */
/* ============================================================================
 * 2. 寄存器地址
 * ==========================================================================*/
/* --- 控制/状态寄存器 --- */
#define HeartRate_REG_PID              0x00U   /* 产品 ID（只读，固定 0x36，作通信自检） */
#define HeartRate_REG_CONFIGURE        0x01U   /* HRS1/HRS2 模式选择（二选一） */
#define HeartRate_REG_INTERRUPT        0x02U   /* HRS 中断标志 + 持久计数 + INT_CTRL */
#define HeartRate_REG_HRS_LT_L         0x03U   /* 中断低阈值低字节（小端在前） */
#define HeartRate_REG_HRS_LT_H         0x04U   /* 中断低阈值高字节 */
#define HeartRate_REG_HRS_HT_L         0x05U   /* 中断高阈值低字节（默认 0xFF） */
#define HeartRate_REG_HRS_HT_H         0x06U   /* 中断高阈值高字节（默认 0xFF） */
#define HeartRate_REG_LED_CAL          0x07U   /* HRS2 LED2 电流校准（0x80 默认） */
#define HeartRate_REG_HRS2_DATA_OFFSET 0x08U   /* HRS2 数据偏移（逐档减 8 counts） */
#define HeartRate_REG_HRS2_CTRL        0x09U   /* HRS2 等待时间/LED 宽度/LED 个数 */
#define HeartRate_REG_HRS2_GAIN_CTRL   0x0AU   /* HRS2 增益 + 像素选择掩码 */
#define HeartRate_REG_RESERVED_B       0x0BU   /* 保留（只读） */
#define HeartRate_REG_RESERVED_C       0x0CU   /* 保留（只读） */
#define HeartRate_REG_HRS1_CTRL        0x0DU   /* HRS1 增益/量程/频率/分辨率/模式 */
#define HeartRate_REG_INT_CTRL         0x0EU   /* 中断使能/模式 + LED1 峰值电流 */
#define HeartRate_REG_SOFT_RESET       0x0FU   /* 软复位：写任意数据即复位芯片 */

/* --- 数据寄存器（只读，16bit，低字节在低地址） --- */
#define HeartRate_REG_HRS2_DATA0_L     0x20U   /* HRS2 像素0 低字节（脉冲模式 ADC） */
#define HeartRate_REG_HRS2_DATA0_H     0x21U   /* HRS2 像素0 高字节 */
#define HeartRate_REG_HRS2_DATA1_L     0x22U
#define HeartRate_REG_HRS2_DATA1_H     0x23U
#define HeartRate_REG_HRS2_DATA2_L     0x24U
#define HeartRate_REG_HRS2_DATA2_H     0x25U
#define HeartRate_REG_HRS2_DATA3_L     0x26U
#define HeartRate_REG_HRS2_DATA3_H     0x27U

#define HeartRate_REG_HRS1_DATA0_L     0x28U   /* HRS1 像素0 低字节（连续模式 ADC） */
#define HeartRate_REG_HRS1_DATA0_H     0x29U
#define HeartRate_REG_HRS1_DATA1_L     0x2AU
#define HeartRate_REG_HRS1_DATA1_H     0x2BU
#define HeartRate_REG_HRS1_DATA2_L     0x2CU
#define HeartRate_REG_HRS1_DATA2_H     0x2DU
#define HeartRate_REG_HRS1_DATA3_L     0x2EU
#define HeartRate_REG_HRS1_DATA3_H     0x2FU


/* ============================================================================
 * 3. 寄存器位定义
 * ==========================================================================*/
/* --- CONFIGURE (0x01)：HRS2_EN[7] RSV[6:4] HRS1_EN[3] RSV[2:0] ---
 * 复位值描述矛盾：Table 6 写 0x00，Table 8 逐位 bit2:0 默认=1。
 * 显式写全，勿依赖默认。同一时刻 HRS1/HRS2 只能开一个。 */
#define HeartRate_CONF_HRS2_EN         (1U << 7)   /* 1=HRS2 脉冲模式使能（像素由 HRS2_POS 选、增益由 HRS2_GAIN） */
#define HeartRate_CONF_HRS1_EN         (1U << 3)   /* 1=HRS1 连续模式使能（LED1 常亮，结果存 HRS1_DATA0） */

/* --- INTERRUPT (0x02)：HRS2_FLAG[7] HRS2_Persist[6:5] RSV[4] HRS1_FLAG[3] HRS1_Persist[2:1] INT_CTRL[0] --- */
#define HeartRate_INT_HRS2_FLAG        (1U << 7)   /* HRS2 中断事件标志（写 0 清除） */
#define HeartRate_INT_HRS2_PRST_POS    5U
#define HeartRate_INT_HRS2_PRST_MASK   (0x03U << 5)
#define HeartRate_INT_HRS1_FLAG        (1U << 3)   /* HRS1 中断事件标志（写 0 清除） */
#define HeartRate_INT_HRS1_PRST_POS    1U
#define HeartRate_INT_HRS1_PRST_MASK   (0x03U << 1)
#define HeartRate_INT_INT_CTRL         (1U << 0)   /* 0=只使能 HRS2 中断；1=只使能 HRS1 中断（受 INT_EN 控制） */

/* HRS 持久计数（写入 PRST 段：连续 N 次越过阈值才触发中断，滤抖动） */
#define HeartRate_PRST_1_TIME          0x0U
#define HeartRate_PRST_2_TIMES         0x1U
#define HeartRate_PRST_4_TIMES         0x2U
#define HeartRate_PRST_8_TIMES         0x3U

/* --- HRS2_CTRL (0x09)：RSV[7] HRS2_WAIT_TIME[6:4] LED_WIDTH[3:2] LED_CNT[1:0] ---
 * 复位值 0x40：连续检测关分频、WAIT=100ms、LED_WIDTH=128、LED_CNT=1 */
#define HeartRate_HRS2_DIVIDE          (1U << 7)   /* 1=按 WAIT_TIME 分频；0=连续转换 */
#define HeartRate_HRS2_WAIT_POS        4U
#define HeartRate_HRS2_WAIT_MASK       (0x07U << 4)
#define HeartRate_HRS2_WIDTH_POS       2U
#define HeartRate_HRS2_WIDTH_MASK      (0x03U << 2)
#define HeartRate_HRS2_CNT_POS         0U
#define HeartRate_HRS2_CNT_MASK        (0x03U << 0)

/* WAIT_TIME 取值（写入 [6:4] 段） */
#define HeartRate_HRS2_WAIT_CONT       0x0U    /* 连续检测 */
#define HeartRate_HRS2_WAIT_1P5625MS   0x1U    /* 1.5625 ms */
#define HeartRate_HRS2_WAIT_6P25MS     0x2U    /* 6.25 ms */
#define HeartRate_HRS2_WAIT_25MS       0x3U    /* 25 ms */
#define HeartRate_HRS2_WAIT_100MS      0x4U    /* 100 ms（复位默认） */
#define HeartRate_HRS2_WAIT_400MS      0x5U    /* 400 ms */
#define HeartRate_HRS2_WAIT_1P6S       0x6U    /* 1.6 s */
#define HeartRate_HRS2_WAIT_6P4S       0x7U    /* 6.4 s */

/* LED_WIDTH 取值：LED1 每脉冲点亮宽度 */
#define HeartRate_HRS2_WIDTH_8         0x0U    /* 8 counts */
#define HeartRate_HRS2_WIDTH_32        0x1U    /* 32 counts */
#define HeartRate_HRS2_WIDTH_128       0x2U    /* 128 counts（复位默认） */
#define HeartRate_HRS2_WIDTH_512       0x3U    /* 512 counts */

/* LED_CNT 取值：每周期 LED 脉冲个数 */
#define HeartRate_HRS2_CNT_1           0x0U    /* 1（复位默认） */
#define HeartRate_HRS2_CNT_4           0x1U
#define HeartRate_HRS2_CNT_16          0x2U
#define HeartRate_HRS2_CNT_64          0x3U

/* --- HRS2_GAIN_CTRL (0x0A)：HRS2_GAIN[7] HRS2_POS[6:0] --- */
#define HeartRate_HRS2_GAIN            (1U << 7)   /* 0=增益 1×；1=增益 10× */
#define HeartRate_HRS2_POS_MASK        0x7FU        /* 每一位标记一个光敏像素（位7 未用） */

/* --- HRS1_CTRL (0x0D)：HRS_GAIN[7] HRS_RANGE[6] HRS_FREQ[5:3] HRS_RES[2:1] IR_MODE[0] ---
 *    复位值矛盾：Table 6 写 0x32（=GAIN1×/RANGE1×/IR模式），
 *    Table 20 逐位默认（GAIN=1、RANGE=1、FREQ=110、RES=01、IR_MODE=1）对应 0xF3。
 *    驱动必须显式写目标值（心率推荐 0xF3），不要读回默认值当参考。 */
#define HeartRate_HRS1_GAIN            (1U << 7)   /* 0=增益 1×；1=增益 5× */
#define HeartRate_HRS1_RANGE           (1U << 6)   /* 0=量程 1×(满 65536 lux，1 lux/count)；1=量程 8×(低光，满 8192 lux，0.125 lux/count) */
#define HeartRate_HRS1_FREQ_POS        3U
#define HeartRate_HRS1_FREQ_MASK       (0x07U << 3)
#define HeartRate_HRS1_RES_POS         1U
#define HeartRate_HRS1_RES_MASK        (0x03U << 1)
#define HeartRate_HRS1_IR_MODE         (1U << 0)   /* 0=IR 模式；1=HRS 模式（心率必须=1） */

/* HRS_FREQ 取值：ADC 时钟频率 → 每帧检测周期/数据率，关系是除以2^(ADC的位数)*/
#define HeartRate_HRS1_FREQ_2P62MHZ    0x0U    /* 2.62144 MHz，1.5625 ms ≈ 640 Hz */
#define HeartRate_HRS1_FREQ_1P31MHZ    0x1U    /* 1.31072 MHz，3.125 ms ≈ 320 Hz */
#define HeartRate_HRS1_FREQ_655KHZ     0x2U    /* 655.36 kHz，6.25 ms ≈ 160 Hz */
#define HeartRate_HRS1_FREQ_327KHZ     0x3U    /* 327.68 kHz，12.5 ms ≈ 80 Hz（运动场景） */
#define HeartRate_HRS1_FREQ_163KHZ     0x4U    /* 163.84 kHz，25 ms ≈ 40 Hz */
#define HeartRate_HRS1_FREQ_81KHZ      0x5U    /* 81.92 kHz，50 ms ≈ 20 Hz */
#define HeartRate_HRS1_FREQ_40KHZ      0x6U    /* 40.96 kHz，100 ms = 10 Hz（默认/静息心率） */
#define HeartRate_HRS1_FREQ_20KHZ      0x7U    /* 20.48 kHz，200 ms = 5 Hz（最低功耗） */

/* HRS_RES 取值：ADC 分辨率 */
#define HeartRate_HRS1_RES_10BIT       0x0U
#define HeartRate_HRS1_RES_12BIT       0x1U    /* 默认 */
#define HeartRate_HRS1_RES_14BIT       0x2U
#define HeartRate_HRS1_RES_16BIT       0x3U

/* --- INT_CTRL (0x0E)：INT_EN[7] INT_MODE1[6] INT_MODE2[5] INT_MODE3[4] RSV[3] HRS2_DR[2:0] ---
 * 复位值 0x90：INT_EN=1、INT_MODE3=1（默认）、HRS2_DR=000（2.5mA） */
#define HeartRate_INTE_EN              (1U << 7)   /* 1=中断使能（默认）；0=关闭（0x02 的 INT_CTRL 也无效） */
#define HeartRate_INTE_MODE1           (1U << 6)   /* 1=上穿高阈值拉低 INT、下穿低阈值释放（窗口比较） */
#define HeartRate_INTE_MODE2           (1U << 5)   /* 1=高于高阈值触发、低于低阈值释放（滞回） */
#define HeartRate_INTE_MODE3           (1U << 4)   /* 1=超过高阈值或低于低阈值都触发，否则释放（复位默认） */
#define HeartRate_INTE_HRS2_DR_POS     0U
#define HeartRate_INTE_HRS2_DR_MASK    (0x07U << 0)

/* HRS2_DR 取值：LED1（IR LED）峰值电流；平均电流 = 峰值 / 500（内部占空比 1/500） */
#define HeartRate_HRS2_DR_2P5MA        0x0U    /* 2.5 mA（复位默认） */
#define HeartRate_HRS2_DR_5MA          0x1U    /* 5.0 mA */
#define HeartRate_HRS2_DR_7P5MA        0x2U    /* 7.5 mA */
#define HeartRate_HRS2_DR_12P5MA       0x3U    /* 12.5 mA */
#define HeartRate_HRS2_DR_25MA         0x4U    /* 25 mA */
#define HeartRate_HRS2_DR_50MA         0x5U    /* 50 mA */
#define HeartRate_HRS2_DR_100MA        0x6U    /* 100 mA */
#define HeartRate_HRS2_DR_200MA        0x7U    /* 200 mA（峰值上限，靠占空比控平均电流） */

/* ============================================================================
 * 4. 固定值 / 自检
 * ==========================================================================*/
#define HeartRate_PID_VALUE            0x36U   /* 读 0x00 应得到 0x36，否则查接线/供电 */
#define HeartRate_SOFT_RESET_VALUE     0x01U   /* 写 0x0F 任意值即复位 */
#define HeartRate_Default_VALUE        0x00U   /* 默认值 */
/* ============================================================================
 * 5. 常用配置快捷值（写进 I2C 即可用）
 * ==========================================================================*/

/* HRS1 心率检测档：5×增益 + 8×低光(高灵敏度) + 100ms(10Hz) + 12bit + HRS模式 = 0xF3 */
#define HeartRate_CFG_HRS1_WATCH       ((1U << 7) | (1U << 6) | \
                                     (HeartRate_HRS1_FREQ_40KHZ << HeartRate_HRS1_FREQ_POS) | \
                                     (HeartRate_HRS1_RES_12BIT << HeartRate_HRS1_RES_POS) | \
                                     HeartRate_HRS1_IR_MODE)   
/* HRS1 心率检测档：5×增益 + 8×低光(高灵敏度) + 1.5625ms(640Hz) + 16bit + HRS模式 = 0xC7 */
#define HeartRate_CFG_HRS1_WATCH_2       ((1U << 7) | (1U << 6) | \
                                     (HeartRate_HRS1_FREQ_2P62MHZ << HeartRate_HRS1_FREQ_POS) | \
                                     (HeartRate_HRS1_RES_16BIT << HeartRate_HRS1_RES_POS) | \
                                     HeartRate_HRS1_IR_MODE)                          /* 0xC7 */                                 
/* HRS1 快速采样档（运动场景）：12.5ms ≈ 80Hz，其余同手表档 = 0xDB */
#define HeartRate_CFG_HRS1_FAST        ((1U << 6) | \
                                     (HeartRate_HRS1_FREQ_327KHZ << HeartRate_HRS1_FREQ_POS) | \
                                     (HeartRate_HRS1_RES_12BIT << HeartRate_HRS1_RES_POS) | \
                                     HeartRate_HRS1_IR_MODE)                          /* 0xDB */

/* HRS2 待机检测档：连续 + WAIT=100ms + LED_WIDTH=128 + LED_CNT=1
 * 注意：Table 16 逐位默认（WAIT=100/WIDTH=10/CNT=00）对应 0x48，
 * 而 Table 6 写复位 0x40（按位解读 LED_WIDTH=8）——又一处置手册矛盾，显式写 0x48。 */
#define HeartRate_CFG_HRS2_CTRL_WATCH  ((HeartRate_HRS2_WAIT_100MS << HeartRate_HRS2_WAIT_POS) | \
                                     (HeartRate_HRS2_WIDTH_128 << HeartRate_HRS2_WIDTH_POS) | \
                                     (HeartRate_HRS2_CNT_1 << HeartRate_HRS2_CNT_POS))    /* 0x48 */

/* ============================================================================
 * 6. 换算常量
 * ==========================================================================*/
/* HRS1 连续模式灵敏度：1 LSB = 1 lux（量程 1×）；低光模式 0.125 lux/LSB（量程 8×） */
#define HeartRate_LUX_PER_COUNT_NORMAL 1.0f
#define HeartRate_LUX_PER_COUNT_LOW    0.125f
/* HRS1 量程满码对应照度 */
#define HeartRate_FULL_SCALE_NORMAL    65536.0f    /* lux，量程 1× */
#define HeartRate_FULL_SCALE_LOW       8192.0f     /* lux，量程 8× */

typedef enum
{
    HeartRate_SUCCESS = 0,
    HeartRate_ARGU_ERROR,
    HeartRate_CONNECT_ERROR,
    HeartRate_INIT_ERROR
} HeartRate_Status_t;


HeartRate_Status_t HeartRate_Get_ID(uint8_t *id);
HeartRate_Status_t HeartRate_Init(void);
HeartRate_Status_t HeartRate_Enable(void);
HeartRate_Status_t HeartRate_Disable(void);
HeartRate_Status_t HeartRate_Get_Value(uint16_t *data);
float HeartRateCalculate(float PPM);
#endif
