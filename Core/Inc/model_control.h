/**
 * @file    model_control.h
 * @brief   已知模型传递函数计算 —— 幅频响应与所需输入计算
 */

#ifndef __MODEL_CONTROL_H
#define __MODEL_CONTROL_H

#ifdef __cplusplus
extern "C" {
#endif

#include "app_config.h"
#include "app_error.h"
#include <stdint.h>

/* ======================== 模型频率范围 ======================== */
#define MODEL_FREQ_MIN_HZ   100U
#define MODEL_FREQ_MAX_HZ   3000U
#define MODEL_FREQ_STEP_HZ  100U

/* ======================== 目标电压范围 ======================== */
#define MODEL_TARGET_VPP_MIN    1.0f
#define MODEL_TARGET_VPP_MAX    2.0f
#define MODEL_TARGET_VPP_STEP   0.1f

/* ======================== 传递函数参数 ======================== */
/*
 * H(s) = 5 / (1e-8·s² + 3e-4·s + 1)
 *
 * 幅频响应:
 *   |H(jω)| = 5 / sqrt( (1 - 1e-8·ω²)² + (3e-4·ω)² )
 *
 * 其中 ω = 2πf
 */
#define MODEL_NUMERATOR         5.0f
#define MODEL_COEFF_S2          1e-8f     /* s² 项系数 */
#define MODEL_COEFF_S1          3e-4f     /* s 项系数 */

/* ======================== 逐频点校准结构 ======================== */
typedef struct
{
    uint32_t frequency_hz;
    float    gain_correction;    /* 增益修正系数, 默认 1.0 */
} FrequencyCorrection_t;

/* ======================== 接口 ======================== */

/**
 * @brief  计算已知模型在指定频率下的幅频响应 |H(jω)|
 * @param  frequency_hz  频率 (Hz)
 * @retval |H(jω)| 值, 出错返回 0.0f
 */
float Model_CalculateMagnitude(uint32_t frequency_hz);

/**
 * @brief  计算达到目标输出 Vpp 所需的模型输入 Vpp
 * @param  frequency_hz        频率 (Hz)
 * @param  target_output_vpp   目标输出峰峰值 (Vpp)
 * @param  required_input_vpp  输出: 所需输入峰峰值 (Vpp)
 * @retval HAL_OK 成功, 其他值失败
 *
 * 计算:
 *   V_required = V_target / |H(j2πf)|
 *   V_corrected = V_required × K_correction(f)
 *
 * 校准系数 K_correction 默认 = 1.0, 可通过 SetCalibrationTable 设置。
 */
HAL_StatusTypeDef Model_CalculateRequiredInput(
    uint32_t frequency_hz,
    float target_output_vpp,
    float *required_input_vpp);

/**
 * @brief  设置逐频点校准表
 * @param  table  校准表数组指针
 * @param  count  表项数量
 * @note   传入 NULL 则清除校准表, 所有系数恢复 1.0
 */
void Model_SetCalibrationTable(const FrequencyCorrection_t *table, uint32_t count);

/**
 * @brief  获取指定频率的校准系数
 * @param  frequency_hz  频率 (Hz)
 * @retval 校准系数, 未找到则返回 1.0
 */
float Model_GetCalibrationFactor(uint32_t frequency_hz);

/**
 * @brief  检查频率是否在模型范围内
 * @param  frequency_hz  频率 (Hz)
 * @retval true 合法
 */
bool Model_IsFrequencyValid(uint32_t frequency_hz);

/**
 * @brief  检查目标电压是否合法
 * @param  target_vpp  目标电压 (Vpp)
 * @retval true 合法
 */
bool Model_IsTargetVppValid(float target_vpp);

#ifdef __cplusplus
}
#endif

#endif /* __MODEL_CONTROL_H */
