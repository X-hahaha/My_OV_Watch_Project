#ifndef __COMPASS_H__
#define __COMPASS_H__
#include "stdint.h"
#include "main.h"
/**
 ******************************************************************************
 * @file    compass.h
 * @brief   LSM303DLHC 寄存器宏定义与值定义（3D 加速度计 + 3D 磁力计电子罗盘）
 *
 * 依据    : ST LSM303DLHC 数据手册 Doc ID 018771 Rev 1 (2011-04)
 *
 * 两颗"从机"提醒：
 *   - 加速度计: 7 位地址 0x19，寄存器区 0x20~0x3D，数据小端（L 在前）
 *   - 磁力计  : 7 位地址 0x1E，寄存器区 0x00~0x0C + 0x31/0x32，数据大端（H 在前，顺序 X/Z/Y）
 *   - 加速度计连续读 6 字节须写起始地址 0xA8（SUB bit7=1 开启自动递增）
 *   - 磁力计地址指针自动递增，写 0x03 即可连续读 6 字节
 ******************************************************************************
 */

/* ============================================================================
 * 1. I2C 从机地址
 * ==========================================================================*/
#define COMPASS_ACC_I2C_ADDR         0x19U    /* 加速度计 7 位地址 */
#define COMPASS_MAG_I2C_ADDR         0x1EU    /* 磁力计   7 位地址 */
/* ============================================================================
 * 2. 加速度计寄存器地址（从机 0x19）
 * ==========================================================================*/
/* --- 控制寄存器 --- */
#define COMPASS_REG_CTRL1_A          0x20U   /* 数据刷新速率 + 低功耗 + 三轴使能 */
#define COMPASS_REG_CTRL2_A          0x21U   /* 高通滤波配置 */
#define COMPASS_REG_CTRL3_A          0x22U   /* INT1 中断源映射 */
#define COMPASS_REG_CTRL4_A          0x23U   /* BDU/字节序/满量程/高分辨率 */
#define COMPASS_REG_CTRL5_A          0x24U   /* BOOT/FIFO/中断锁存 */
#define COMPASS_REG_CTRL6_A          0x25U   /* PAD2 中断映射/有效电平 */
#define COMPASS_REG_REFERENCE_A      0x26U   /* 中断参考值（配合高通滤波） */

/* --- 状态与数据寄存器 --- */
#define COMPASS_REG_STATUS_A         0x27U   /* 过载/数据就绪标志 */
#define COMPASS_REG_OUT_X_L_A        0x28U   /* X 低字节（小端在前） */
#define COMPASS_REG_OUT_X_H_A        0x29U   /* X 高字节 */
#define COMPASS_REG_OUT_Y_L_A        0x2AU
#define COMPASS_REG_OUT_Y_H_A        0x2BU
#define COMPASS_REG_OUT_Z_L_A        0x2CU
#define COMPASS_REG_OUT_Z_H_A        0x2DU

/* --- FIFO --- */
#define COMPASS_REG_FIFO_CTRL_A      0x2EU   /* FIFO 模式/触发源/水位 */
#define COMPASS_REG_FIFO_SRC_A       0x2FU   /* FIFO 状态/已存样本数 */

/* --- 中断 1 组 --- */
#define COMPASS_REG_INT1_CFG_A       0x30U   /* 中断1 事件使能/AOI/6D */
#define COMPASS_REG_INT1_SRC_A       0x31U   /* 中断1 状态（读后清除） */
#define COMPASS_REG_INT1_THS_A       0x32U   /* 中断1 阈值（1LSB = FS/128） */
#define COMPASS_REG_INT1_DURATION_A  0x33U   /* 中断1 持续时间（1LSB = 1/ODR） */

/* --- 中断 2 组 --- */
#define COMPASS_REG_INT2_CFG_A       0x34U
#define COMPASS_REG_INT2_SRC_A       0x35U
#define COMPASS_REG_INT2_THS_A       0x36U
#define COMPASS_REG_INT2_DURATION_A  0x37U

/* --- CLICK（敲击检测） --- */
#define COMPASS_REG_CLICK_CFG_A      0x38U   /* 各轴单击/双击使能 */
#define COMPASS_REG_CLICK_SRC_A      0x39U   /* 敲击事件状态 */
#define COMPASS_REG_CLICK_THS_A      0x3AU   /* 敲击阈值（1LSB = FS/128） */
#define COMPASS_REG_TIME_LIMIT_A     0x3BU   /* 单击时间窗（1LSB = 1/ODR） */
#define COMPASS_REG_TIME_LATENCY_A   0x3CU   /* 双击间隔（1LSB = 1/ODR） */
#define COMPASS_REG_TIME_WINDOW_A    0x3DU   /* 双击窗口（1LSB = 1/ODR） */

/* 注意：本芯片加速度计无 WHO_AM_I 寄存器（靠 I2C 应答 + 读磁力计 IR 寄存器自检） */

/* ============================================================================
 * 3. 磁力计寄存器地址（从机 0x1E）
 * ==========================================================================*/
#define COMPASS_REG_CRA_REG_M        0x00U   /* 温度使能 + 数据刷新速率 DO */
#define COMPASS_REG_CRB_REG_M        0x01U   /* 增益选择 GN（满量程） */
#define COMPASS_REG_MR_REG_M         0x02U   /* 工作模式 MD（默认睡眠！） */

#define COMPASS_REG_OUT_X_H_M        0x03U   /* X 高字节（大端在前） */
#define COMPASS_REG_OUT_X_L_M        0x04U
#define COMPASS_REG_OUT_Z_H_M        0x05U   /* 顺序是 X/Z/Y，不是 X/Y/Z！ */
#define COMPASS_REG_OUT_Z_L_M        0x06U
#define COMPASS_REG_OUT_Y_H_M        0x07U
#define COMPASS_REG_OUT_Y_L_M        0x08U

#define COMPASS_REG_SR_REG_M         0x09U   /* LOCK/DRDY */

/* 通信自检 ID（固定值，读回匹配即 I2C 通） */
#define COMPASS_REG_IRA_REG_M        0x0AU   /* = 0x48 */
#define COMPASS_REG_IRB_REG_M        0x0BU   /* = 0x34 */
#define COMPASS_REG_IRC_REG_M        0x0CU   /* = 0x33 */

/* 温度（磁力计模块内，12bit，8 LSB/°C，2 补码；需 CRA TEMP_EN=1） */
#define COMPASS_REG_TEMP_OUT_H_M     0x31U
#define COMPASS_REG_TEMP_OUT_L_M     0x32U

/* ============================================================================
 * 4. 加速度计寄存器位定义
 * ==========================================================================*/
/* --- CTRL_REG1_A (0x20)：ODR3-0[7:4] LPen[3] Zen[2] Yen[1] Xen[0] ---
 * 复位值 0x07：三轴使能但 ODR=0000 掉电 —— 上电后必须配 ODR 才会出数据 */
#define COMPASS_CTRL1_ODR_POS        4U
#define COMPASS_CTRL1_RESET          0x07U
#define COMPASS_CTRL1_LPEN           (1U << 3)   /* 1=低功耗模式 */
#define COMPASS_CTRL1_ZEN            (1U << 2)   /* 1=Z 轴使能 */
#define COMPASS_CTRL1_YEN            (1U << 1)   /* 1=Y 轴使能 */
#define COMPASS_CTRL1_XEN            (1U << 0)   /* 1=X 轴使能 */
/* ODR 取值（写入 ODR<3:0> 段） */
#define COMPASS_ODR_POWER_DOWN       0x0U    /* 掉电（复位默认） */
#define COMPASS_ODR_1HZ              0x1U    /* 1 Hz */
#define COMPASS_ODR_10HZ             0x2U    /* 10 Hz */
#define COMPASS_ODR_25HZ             0x3U    /* 25 Hz */
#define COMPASS_ODR_50HZ             0x4U    /* 50 Hz */
#define COMPASS_ODR_100HZ            0x5U    /* 100 Hz */
#define COMPASS_ODR_200HZ            0x6U    /* 200 Hz */
#define COMPASS_ODR_400HZ            0x7U    /* 400 Hz */
#define COMPASS_ODR_1620HZ_LP        0x8U    /* 1.62 kHz（仅低功耗模式） */
#define COMPASS_ODR_1344HZ_NORM      0x9U    /* 1.344 kHz（正常模式） */
#define COMPASS_ODR_5376HZ_LP        0x9U    /* 5.376 kHz（仅低功耗模式，同编码） */

/* --- CTRL_REG2_A (0x21)：HPM[7:6] HPCF[5:4] FDS[3] HPCLICK[2] HPIS2[1] HPIS1[0] --- */
#define COMPASS_CTRL2_HPM_POS        6U
#define COMPASS_CTRL2_HPM_MASK       (0x03U << 6)
#define COMPASS_CTRL2_HPCF_POS       4U
#define COMPASS_CTRL2_HPCF_MASK      (0x03U << 4)
#define COMPASS_CTRL2_FDS            (1U << 3)   /* 1=滤波后数据送输出寄存器 */
#define COMPASS_CTRL2_HPCLICK        (1U << 2)   /* 1=CLICK 功能经过高通滤波 */
#define COMPASS_CTRL2_HPIS2          (1U << 1)   /* 1=INT2 的中断经过高通滤波 */
#define COMPASS_CTRL2_HPIS1          (1U << 0)   /* 1=INT1 的中断经过高通滤波 */
/* 高通滤波模式 HPM */
#define COMPASS_HPM_NORMAL_RESET     0x0U    /* 常规模式（读 REFERENCE 复位） */
#define COMPASS_HPM_REFERENCE        0x1U    /* 以 REFERENCE_A 为参考信号 */
#define COMPASS_HPM_NORMAL           0x2U    /* 常规模式 */
#define COMPASS_HPM_AUTORESET        0x3U    /* 中断事件后自动复位 */

/* --- CTRL_REG3_A (0x22)：INT1 中断源映射（置 1 使能对应事件输出到 INT1） --- */
#define COMPASS_CTRL3_I1_CLICK       (1U << 7)   /* CLICK 中断 → INT1 */
#define COMPASS_CTRL3_I1_AOI1        (1U << 6)   /* 中断1(阈值比较) → INT1 */
#define COMPASS_CTRL3_I1_AOI2        (1U << 5)   /* 中断2(阈值比较) → INT1 */
#define COMPASS_CTRL3_I1_DRDY1       (1U << 4)   /* 数据就绪 → INT1 */
#define COMPASS_CTRL3_I1_DRDY2       (1U << 3)   /* 数据就绪 → INT1（与 DRDY1 复用） */
#define COMPASS_CTRL3_I1_WTM         (1U << 2)   /* FIFO 水位 → INT1 */
#define COMPASS_CTRL3_I1_OVERRUN     (1U << 1)   /* FIFO 溢出 → INT1 */

/* --- CTRL_REG4_A (0x23)：BDU[7] BLE[6] FS[5:4] HR[3] 0[2:1] SIM[0] --- */
#define COMPASS_CTRL4_BDU            (1U << 7)   /* 1=数据更新被锁定，读完高低字节才更新（防撕裂，推荐开） */
#define COMPASS_CTRL4_BLE            (1U << 6)   /* 0=小端（低字节在前，默认）；1=大端 */
#define COMPASS_CTRL4_FS_POS         4U
#define COMPASS_CTRL4_FS_MASK        (0x03U << 4)
#define COMPASS_CTRL4_HR             (1U << 3)   /* 1=高分辨率模式（正常模式必须置 1） */
#define COMPASS_CTRL4_SIM            (1U << 0)   /* SPI 模式：0=4 线，1=3 线 */
/* 满量程 FS（对应灵敏度见第 8 节） */
#define COMPASS_FS_2G                 0x0U    /* ±2g，  灵敏度 1 mg/LSB */
#define COMPASS_FS_4G                 0x1U    /* ±4g，  灵敏度 2 mg/LSB */
#define COMPASS_FS_8G                 0x2U    /* ±8g，  灵敏度 4 mg/LSB */
#define COMPASS_FS_16G                0x3U    /* ±16g， 灵敏度 12 mg/LSB */

/* --- CTRL_REG5_A (0x24) --- */
#define COMPASS_CTRL5_BOOT           (1U << 7)   /* 1=重启存储器内容（写 1 后自动清 0） */
#define COMPASS_CTRL5_FIFO_EN        (1U << 6)   /* 1=FIFO 使能 */
#define COMPASS_CTRL5_LIR_INT1       (1U << 3)   /* 1=INT1 中断锁存（读 INT1_SRC 清除） */
#define COMPASS_CTRL5_D4D_INT1       (1U << 2)   /* 1=INT1 使能 4D 检测 */
#define COMPASS_CTRL5_LIR_INT2       (1U << 1)
#define COMPASS_CTRL5_D4D_INT2       (1U << 0)

/* --- CTRL_REG6_A (0x25)：PAD2（INT2 引脚）功能映射 --- */
#define COMPASS_CTRL6_I2_CLICKEN     (1U << 7)   /* CLICK → PAD2 */
#define COMPASS_CTRL6_I2_INT1        (1U << 6)   /* 中断1 → PAD2 */
#define COMPASS_CTRL6_I2_INT2        (1U << 5)   /* 中断2 → PAD2 */
#define COMPASS_CTRL6_BOOT_I1        (1U << 4)   /* BOOT 状态 → PAD2 */
#define COMPASS_CTRL6_P2_ACT         (1U << 3)   /* 活动状态 → PAD2 */
#define COMPASS_CTRL6_H_LACTIVE      (1U << 1)   /* 1=中断低有效；0=高有效（默认） */

/* --- STATUS_REG_A (0x27) --- */
#define COMPASS_STATUS_ZYXOR         (1U << 7)   /* XYZ 数据过载（新数据覆盖旧数据） */
#define COMPASS_STATUS_ZOR           (1U << 6)
#define COMPASS_STATUS_YOR           (1U << 5)
#define COMPASS_STATUS_XOR           (1U << 4)
#define COMPASS_STATUS_ZYXDA         (1U << 3)   /* XYZ 新数据就绪（轮询这个位） */
#define COMPASS_STATUS_ZDA           (1U << 2)
#define COMPASS_STATUS_YDA           (1U << 1)
#define COMPASS_STATUS_XDA           (1U << 0)

/* --- FIFO_CTRL_REG_A (0x2E)：FM[7:6] TR[5] FTH[4:0] --- */
#define COMPASS_FIFO_FM_POS          6U
#define COMPASS_FIFO_FM_MASK         (0x03U << 6)
#define COMPASS_FIFO_TR              (1U << 5)   /* 触发源：0=INT1，1=INT2 */
#define COMPASS_FIFO_FTH_POS         0U
#define COMPASS_FIFO_FTH_MASK        0x1FU
/* FIFO 模式 */
#define COMPASS_FIFO_BYPASS          0x0U    /* 旁路（默认，不用 FIFO 就保持这个） */
#define COMPASS_FIFO_MODE            0x1U    /* FIFO：存满 FTH 个后停止 */
#define COMPASS_FIFO_STREAM          0x2U    /* 流式：存满后覆盖最旧 */
#define COMPASS_FIFO_TRIGGER         0x3U    /* 触发模式 */

/* --- FIFO_SRC_REG_A (0x2F) --- */
#define COMPASS_FIFO_SRC_WTM         (1U << 7)   /* 达到水位阈值 */
#define COMPASS_FIFO_SRC_OVRN        (1U << 6)   /* FIFO 溢出 */
#define COMPASS_FIFO_SRC_EMPTY       (1U << 5)   /* FIFO 空 */
#define COMPASS_FIFO_SRC_FSS_POS     0U
#define COMPASS_FIFO_SRC_FSS_MASK    0x1FU        /* 已存样本数 */

/* --- INT1_CFG_A (0x30) / INT2_CFG_A (0x34)：AOI[7] 6D[6] ZHIE[5] ZLIE[4] YHIE[3] YLIE[2] XHIE[1] XLIE[0] --- */
#define COMPASS_INT_CFG_AOI          (1U << 7)   /* 0=事件 OR 组合；1=AND 组合 */
#define COMPASS_INT_CFG_6D           (1U << 6)   /* 1=6 方向识别（配合 AOI 见 Table 42） */
#define COMPASS_INT_CFG_ZHIE         (1U << 5)   /* Z 高事件/向上方向 */
#define COMPASS_INT_CFG_ZLIE         (1U << 4)   /* Z 低事件/向下方向 */
#define COMPASS_INT_CFG_YHIE         (1U << 3)
#define COMPASS_INT_CFG_YLIE         (1U << 2)
#define COMPASS_INT_CFG_XHIE         (1U << 1)
#define COMPASS_INT_CFG_XLIE         (1U << 0)

/* --- INT1_SRC_A (0x31) / INT2_SRC_A (0x35)：IA[6] ZH[5] ZL[4] YH[3] YL[2] XH[1] XL[0] --- */
#define COMPASS_INT_SRC_IA           (1U << 6)   /* 中断已产生（读此寄存器后清除） */
#define COMPASS_INT_SRC_ZH           (1U << 5)
#define COMPASS_INT_SRC_ZL           (1U << 4)
#define COMPASS_INT_SRC_YH           (1U << 3)
#define COMPASS_INT_SRC_YL           (1U << 2)
#define COMPASS_INT_SRC_XH           (1U << 1)
#define COMPASS_INT_SRC_XL           (1U << 0)

/* --- CLICK_CFG_A (0x38)：ZD[5] ZS[4] YD[3] YS[2] XD[1] XS[0] --- */
#define COMPASS_CLICK_ZD             (1U << 5)   /* Z 双击 */
#define COMPASS_CLICK_ZS             (1U << 4)   /* Z 单击 */
#define COMPASS_CLICK_YD             (1U << 3)
#define COMPASS_CLICK_YS             (1U << 2)
#define COMPASS_CLICK_XD             (1U << 1)
#define COMPASS_CLICK_XS             (1U << 0)

/* --- CLICK_SRC_A (0x39) --- */
#define COMPASS_CLICK_SRC_IA         (1U << 6)
#define COMPASS_CLICK_SRC_DCLICK     (1U << 5)   /* 检测到双击 */
#define COMPASS_CLICK_SRC_SCLICK     (1U << 4)   /* 检测到单击 */
#define COMPASS_CLICK_SRC_SIGN       (1U << 3)   /* 敲击方向：0=正，1=负 */
#define COMPASS_CLICK_SRC_Z          (1U << 2)
#define COMPASS_CLICK_SRC_Y          (1U << 1)
#define COMPASS_CLICK_SRC_X          (1U << 0)

/* ============================================================================
 * 5. 磁力计寄存器位定义
 * ==========================================================================*/
/* --- CRA_REG_M (0x00)：TEMP_EN[7] 0[6:5] DO[4:2] 0[1:0] ---
 * 复位值 0x10：TEMP_EN=0、DO=100（15Hz）
 * 注意 bit6/5、bit1/0 必须保持 0，否则芯片工作不正常 */
#define COMPASS_CRA_TEMP_EN          (1U << 7)   /* 1=使能温度传感器（需读 0x31/0x32） */
#define COMPASS_CRA_DO_POS           2U
#define COMPASS_CRA_DO_MASK          (0x07U << 2)

/* 磁力计数据输出率 DO */
#define COMPASS_MAG_DO_075HZ         0x0U    /* 0.75 Hz */
#define COMPASS_MAG_DO_15HZ          0x1U    /* 1.5 Hz */
#define COMPASS_MAG_DO_3HZ           0x2U    /* 3 Hz */
#define COMPASS_MAG_DO_75HZ          0x3U    /* 7.5 Hz */
#define COMPASS_MAG_DO_15HZ2         0x4U    /* 15 Hz（复位默认） */
#define COMPASS_MAG_DO_30HZ          0x5U    /* 30 Hz（手表推荐） */
#define COMPASS_MAG_DO_75HZ2         0x6U    /* 75 Hz */
#define COMPASS_MAG_DO_220HZ         0x7U    /* 220 Hz */

/* --- CRB_REG_M (0x01)：GN[7:5] 0[4:0] ---
 * 复位值 0x20：GN=001（±1.3G）
 * bit4~0 必须保持 0 */
#define COMPASS_CRB_GN_POS           5U
#define COMPASS_CRB_GN_MASK          (0x07U << 5)
/* 磁力计增益/满量程（值写入 GN 段；增益 = 满量程 0xF800~0x07FF / ±范围） */
#define COMPASS_MAG_GN_13G           0x1U    /* ±1.3 G：X/Y=1100，Z=980  LSB/Gauss */
#define COMPASS_MAG_GN_19G           0x2U    /* ±1.9 G：X/Y=855， Z=760  LSB/Gauss */
#define COMPASS_MAG_GN_25G           0x3U    /* ±2.5 G：X/Y=670， Z=600  LSB/Gauss */
#define COMPASS_MAG_GN_40G           0x4U    /* ±4.0 G：X/Y=450， Z=400  LSB/Gauss */
#define COMPASS_MAG_GN_47G           0x5U    /* ±4.7 G：X/Y=400， Z=355  LSB/Gauss */
#define COMPASS_MAG_GN_56G           0x6U    /* ±5.6 G：X/Y=330， Z=295  LSB/Gauss */
#define COMPASS_MAG_GN_81G           0x7U    /* ±8.1 G：X/Y=230， Z=205  LSB/Gauss */
/* 注意：GN=000 非法，不要使用 */

/* --- MR_REG_M (0x02)：0[7:2] MD[1:0] ---
 * 复位值 0x03 = 睡眠模式 不写这个寄存器，磁力计永远不出数据 */
#define COMPASS_MR_MD_POS            0U
#define COMPASS_MR_MD_MASK           (0x03U << 0)

/* 磁力计工作模式 MD */
#define COMPASS_MAG_MD_CONTINUOUS    0x0U    /* 连续转换 */
#define COMPASS_MAG_MD_SINGLE        0x1U    /* 单次转换 */
#define COMPASS_MAG_MD_SLEEP         0x2U    /* 睡眠（复位值，含 0x3） */
#define COMPASS_MAG_MD_SLEEP_ALT     0x3U    /* 睡眠（复位值） */

/* --- SR_REG_M (0x09) --- */
#define COMPASS_MAG_SR_LOCK          (1U << 1)   /* 数据寄存器锁存（读到第一字节后置位，读完 6 字节复位） */
#define COMPASS_MAG_SR_DRDY          (1U << 0)   /* 新数据就绪 */

/* --- 通信自检 ID 值 --- */
#define COMPASS_MAG_IRA_VALUE        0x48U
#define COMPASS_MAG_IRB_VALUE        0x34U
#define COMPASS_MAG_IRC_VALUE        0x33U

/* ============================================================================
 * 6. 常用配置 加速度计：10Hz + 三轴加速度使能 + 低功耗模式；磁力计：15Hz + 温度关 + ±1.3G 满量程 + 连续转换模式
 * ==========================================================================*/
/* 加速度计：10Hz + 三轴使能 + 低功耗模式（LPen=1） */
#define COMPASS_ACC_CFG1_10HZ       ((COMPASS_ODR_10HZ << COMPASS_CTRL1_ODR_POS) | \
                                     COMPASS_CTRL1_ZEN | COMPASS_CTRL1_YEN | COMPASS_CTRL1_XEN | COMPASS_CTRL1_LPEN)  /* 0x2F */
/* 加速度计：±4g + BDU   */
#define COMPASS_ACC_CFG4_4G_BDU_HR   ((COMPASS_FS_4G << COMPASS_CTRL4_FS_POS) | COMPASS_CTRL4_BDU)   /* 0x90 */

/* 磁力计：15Hz + 温度关*/
#define COMPASS_MAG_CFG_CRA_15HZ     (COMPASS_MAG_DO_15HZ2 << COMPASS_CRA_DO_POS)                 /* 0x10 */
/* 磁力计：15Hz + 温度传感器使能（TEMP_EN=1，CRA=0x90），读取温度前必须使能 */
#define COMPASS_MAG_CFG_CRA_15HZ_TEMP  (COMPASS_CRA_TEMP_EN | (COMPASS_MAG_DO_15HZ2 << COMPASS_CRA_DO_POS)) /* 0x90 */
/* 磁力计：±1.3G 满量程（地磁场约 0.5G，此档分辨率最高） */
#define COMPASS_MAG_CFG_CRB_13G      (COMPASS_MAG_GN_13G << COMPASS_CRB_GN_POS)                  /* 0x20 */
/* 磁力计：连续转换模式 */
#define COMPASS_MAG_CFG_MR_CONT      COMPASS_MAG_MD_CONTINUOUS                                  /* 0x00 */

/* ============================================================================
 * 7. 加速度计灵敏度速查（mg/LSB，HR 高分辨率模式；普通模式为 4 倍粗）
 * ==========================================================================*/
/* ±2g→1、±4g→2、±8g→4、±16g→12  mg/LSB */

/* ============================================================================
 * 8. 磁力计增益速查（LSB/Gauss）
 * ==========================================================================*/
/* GN   ±范围    X/Y      Z
 * 001  ±1.3    1100     980
 * 010  ±1.9     855     760
 * 011  ±2.5     670     600
 * 100  ±4.0     450     400
 * 101  ±4.7     400     355
 * 110  ±5.6     330     295
 * 111  ±8.1     230     205
 * 换算：gauss = raw / 增益（raw 为 16bit 2 补码） */
#define COMPASS_MAG_GAIN_XY_13G      1100.0f
#define COMPASS_MAG_GAIN_Z_13G       980.0f
#define COMPASS_MAG_GAIN_XY_40G      450.0f
#define COMPASS_MAG_GAIN_Z_40G       400.0f

#define PI 3.1415926
typedef enum
{
    COMPASS_SUCCESS = 0,
    COMPASS_ARGU_ERROR,
    COMPASS_CONNECT_ERROR,
    COMPASS_INIT_ERROR,
    COMPASS_TIMEOUT_ERROR
} Compass_Status_t;


Compass_Status_t Compass_Init(void);
Compass_Status_t Compass_Sleep(void);
Compass_Status_t Compass_Wakeup(void);
Compass_Status_t Compass_Read_Temp(int16_t *temp);
Compass_Status_t Compass_Get_Euler_Angles(float *pitch, float *roll, float *yaw);
Compass_Status_t Compass_Get_Accelerometer(int16_t *A_x, int16_t *A_y, int16_t *A_z);
void Compass_Calculate_Pitch_Roll(int16_t A_x, int16_t A_y, int16_t A_z, float *pitch, float *roll);
float Compass_Calculate_Yaw(int16_t M_x, int16_t M_y, int16_t M_z, float pitch, float roll);


#endif
