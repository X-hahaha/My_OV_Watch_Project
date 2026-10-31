# -----------------------------------------------------------------------------
# CMSIS-DSP 静态库配置（STM32F4 / Cortex-M4F / 单精度浮点 / ARM-GCC工具链）
# -----------------------------------------------------------------------------
# DSP库根路径
set(DSP_ROOT ${CMAKE_CURRENT_SOURCE_DIR})


add_library(cmsis_dsp STATIC)

target_include_directories(cmsis_dsp PUBLIC
                           ${DSP_ROOT}/../Include 
                           ${DSP_ROOT}/Include)

target_compile_definitions(cmsis_dsp PUBLIC
                           ARM_MATH_CM4          # 指定目标内核为Cortex-M4
                           ARM_MATH_LOOPUNROLL   # 开启循环展开，提升FFT运算速度
)

# 收集所有的f32浮点源文件
file(GLOB DSP_BASIC_MATH_SRC
    CONFIGURE_DEPENDS
    ${DSP_ROOT}/Source/BasicMathFunctions/*_f32.c
)

file(GLOB DSP_TRANSFORM_SRC
    CONFIGURE_DEPENDS
    ${DSP_ROOT}/Source/TransformFunctions/arm_cfft*_f32.c
    ${DSP_ROOT}/Source/TransformFunctions/arm_rfft*_f32.c
    ${DSP_ROOT}/Source/TransformFunctions/arm_bitreversal.c
)

file(GLOB DSP_COMPLEX_SRC
    CONFIGURE_DEPENDS
    ${DSP_ROOT}/Source/ComplexMathFunctions/arm_cmplx_mag*_f32.c
)

file(GLOB DSP_FAST_MATH_SRC
    CONFIGURE_DEPENDS
    ${DSP_ROOT}/Source/FastMathFunctions/*_f32.c
)

file(GLOB DSP_STATISTICS_SRC
    CONFIGURE_DEPENDS
    ${DSP_ROOT}/Source/StatisticsFunctions/arm_max_f32.c
)

file(GLOB DSP_SUPPORT_SRC
    CONFIGURE_DEPENDS
    ${DSP_ROOT}/Source/SupportFunctions/arm_copy_f32.c
)

# 公共常量表
set(DSP_COMMON_TABLE_SRC
    ${DSP_ROOT}/Source/CommonTables/arm_common_tables.c
    ${DSP_ROOT}/Source/CommonTables/arm_const_structs.c
    ${DSP_ROOT}/Source/CommonTables/CommonTables.c
)

# 加入编译目标
target_sources(cmsis_dsp
    PRIVATE
        ${DSP_BASIC_MATH_SRC}
        ${DSP_TRANSFORM_SRC}
        ${DSP_COMPLEX_SRC}
        ${DSP_FAST_MATH_SRC}
        ${DSP_STATISTICS_SRC}
        ${DSP_SUPPORT_SRC}
        ${DSP_COMMON_TABLE_SRC}
)


target_link_libraries(${CMAKE_PROJECT_NAME} cmsis_dsp)