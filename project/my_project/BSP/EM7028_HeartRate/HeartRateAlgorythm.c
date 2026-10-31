#include "lowpass.h"
#include "highpass.h"
#include "RingBuf.h"
#include "hann_window_512.h"
#include <string.h>
#include "arm_math.h"


#define HR_Buffer_Size 2048
#define HR_SMPLE_NUM 512
#define HR_CalCulate_Num 50
#define LP_ALPHA 0.6049f
#define HP_ALPHA 0.9391f

#define FFT_SIZE    HR_SMPLE_NUM
#define Fs          50.0f
#define HR_MIN_HZ   0.5f    // 最低心率对应频率
#define HR_MAX_HZ   4.0f    // 最高心率对应频率

static lowpass_filter_instance_t lowpass_instance1 = {0};

static highpass_filter_instance_t highpass_instance1 = {0};
static Ring_BufferTypeDef_t HR_Buffer_Desc = {0};
static uint8_t HR_PPM_Data_Filtered_Buf[HR_Buffer_Size];
static float HR_PPM_Data_Filtered[HR_SMPLE_NUM];

static arm_rfft_instance_f32 rfft_inst;      // 实数fft实例
static arm_cfft_radix4_instance_f32 cfft_inst; // 复杂fft实例
static float32_t rfft_out[2U * FFT_SIZE];  // 实数FFT输出??????
static float32_t fft_mag[(FFT_SIZE / 2) + 1];      // 幅度谱

static void Get_LinerData(uint8_t *data)
{
    uint16_t read_goal = (HR_Buffer_Desc.rd_idx + HR_Buffer_Size) % HR_Buffer_Size;
    if(read_goal == 0)
    {
        memcpy(data, &HR_PPM_Data_Filtered_Buf[HR_Buffer_Desc.rd_idx], HR_Buffer_Size);
    }
    else
    {
        memcpy(data, &HR_PPM_Data_Filtered_Buf[HR_Buffer_Desc.rd_idx], HR_Buffer_Size - read_goal);
        memcpy(data + HR_Buffer_Size - read_goal, &HR_PPM_Data_Filtered_Buf[0], read_goal);
    }
}
static float hr_calculate_heartrate(float32_t *HR_PPM_Filtered)
{
    float32_t peak_val;
    uint32_t  peak_local_idx;

    arm_rfft_f32(&rfft_inst, HR_PPM_Filtered, rfft_out);
    arm_cmplx_mag_f32(rfft_out, fft_mag, (FFT_SIZE / 2) + 1);
    float freq_res = Fs / FFT_SIZE;
    uint32_t idx_min = (uint32_t)ceilf(HR_MIN_HZ / freq_res);  // 约等于5
    uint32_t idx_max = (uint32_t)floorf(HR_MAX_HZ / freq_res); // 约等于41
    if(idx_min < 1) idx_min = 1;
    arm_max_f32(&fft_mag[idx_min], idx_max - idx_min + 1, &peak_val, &peak_local_idx);// 只在有效频段内搜索峰值：传入数组起始地址偏移idx_min
    // 转换为全局索引
    uint32_t peak_idx = idx_min + peak_local_idx;

    // 索引转频率，再转心率
    float peak_freq = (float)peak_idx * Fs / FFT_SIZE;
    float heart_rate = peak_freq * 60.0f;

    return heart_rate;
}

float HeartRateCalculate(float PPM)
{
    float ppm_filtered_lp, ppm_filtered_hp;
    static uint8_t fft_initialized = 0;

    if(!HR_Buffer_Desc.Initialized)
    {
        Ring_Buffer_Init(&HR_Buffer_Desc, HR_PPM_Data_Filtered_Buf, HR_Buffer_Size); //初始化环形缓冲区
    }
    if(!lowpass_instance1.Initialized || !highpass_instance1.Initialized)
    {
        LowPass_Init(&lowpass_instance1, LP_ALPHA); //初始化低通滤波器
        HighPass_Init(&highpass_instance1, HP_ALPHA); //初始化高通滤波器
    }
    if(!fft_initialized)
    {
        arm_rfft_init_f32(&rfft_inst, &cfft_inst, HR_SMPLE_NUM, 0, 1);
        fft_initialized = 1;
    }

    HighPass_Process(&highpass_instance1, PPM, &ppm_filtered_lp); //高通滤波
    LowPass_Process(&lowpass_instance1, ppm_filtered_lp, &ppm_filtered_hp); //低通滤波  

    Ring_Buffer_Write(&HR_Buffer_Desc, (uint8_t *)&ppm_filtered_hp, sizeof(float));  //写入环形缓冲区   

    
    if(Ring_Buffer_IsFull(&HR_Buffer_Desc))
    {
        Get_LinerData((uint8_t *)HR_PPM_Data_Filtered);
        Ring_Buffer_Read(&HR_Buffer_Desc, NULL, sizeof(float) * HR_CalCulate_Num);
        for(uint16_t i = 0; i < FFT_SIZE; i++)
        {
            HR_PPM_Data_Filtered[i] = HR_PPM_Data_Filtered[i] * hann_window_512[i];//加汉宁窗，减少频谱泄露
        }
        return hr_calculate_heartrate(HR_PPM_Data_Filtered);//fft计算心率峰值
    }
    return 0;

}




