/**
 * @file    model_control.c
 * @brief   已知模型传递函数计算实现
 */

#include "model_control.h"
#include <math.h>

/* ======================== 数学常量 ======================== */
#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

/* ======================== 校准表 ======================== */
static const FrequencyCorrection_t *g_cal_table    = NULL;
static uint32_t                     g_cal_table_size = 0U;

/* ======================== 静态辅助 ======================== */

static inline bool FloatIsValid(float value)
{
    if (isnan(value) || isinf(value))
    {
        return false;
    }
    return true;
}

/* ======================== 幅频响应计算 ======================== */

float Model_CalculateMagnitude(uint32_t frequency_hz)
{
    float omega;
    float omega_sq;
    float term1, term2;
    float denominator;
    float magnitude;

    /* 频率检查 */
    if (!Model_IsFrequencyValid(frequency_hz))
    {
        return 0.0f;
    }

    /* ω = 2πf */
    omega = 2.0f * (float)M_PI * (float)frequency_hz;
    omega_sq = omega * omega;

    /*
     * 幅频响应:
     * |H(jω)| = NUMERATOR / sqrt( (1 - COEFF_S2·ω²)² + (COEFF_S1·ω)² )
     *
     * 其中:
     *   COEFF_S2 = 1e-8
     *   COEFF_S1 = 3e-4
     *   NUMERATOR = 5
     */

    /* term1 = 1 - COEFF_S2 × ω² */
    term1 = 1.0f - MODEL_COEFF_S2 * omega_sq;

    /* term2 = COEFF_S1 × ω */
    term2 = MODEL_COEFF_S1 * omega;

    /* denominator = sqrt(term1² + term2²) */
    denominator = sqrtf(term1 * term1 + term2 * term2);

    /* 检查除零 */
    if (denominator < FLOAT_EPSILON)
    {
        return 0.0f;
    }

    magnitude = MODEL_NUMERATOR / denominator;

    /* 检查结果合法性 */
    if (!FloatIsValid(magnitude))
    {
        return 0.0f;
    }

    return magnitude;
}

/* ======================== 所需输入计算 ======================== */

HAL_StatusTypeDef Model_CalculateRequiredInput(
    uint32_t frequency_hz,
    float target_output_vpp,
    float *required_input_vpp)
{
    float magnitude;
    float required;
    float correction;

    /* 空指针检查 */
    if (required_input_vpp == NULL)
    {
        App_SetError(APP_ERROR_PARAMETER);
        return HAL_ERROR;
    }

    /* 频率合法性 */
    if (!Model_IsFrequencyValid(frequency_hz))
    {
        App_SetError(APP_ERROR_PARAMETER);
        return HAL_ERROR;
    }

    /* 目标电压合法性 */
    if (!Model_IsTargetVppValid(target_output_vpp))
    {
        App_SetError(APP_ERROR_PARAMETER);
        return HAL_ERROR;
    }

    /* 计算幅频响应 */
    magnitude = Model_CalculateMagnitude(frequency_hz);

    /* 检查幅度是否有效 */
    if ((magnitude < FLOAT_EPSILON) || (!FloatIsValid(magnitude)))
    {
        App_SetError(APP_ERROR_MODEL_CALCULATION);
        return HAL_ERROR;
    }

    /*
     * V_required = V_target / |H(jω)|
     */
    required = target_output_vpp / magnitude;

    /* 合法性检查 */
    if (!FloatIsValid(required))
    {
        App_SetError(APP_ERROR_MODEL_CALCULATION);
        return HAL_ERROR;
    }

    /*
     * 应用逐频点校准修正:
     * V_corrected = V_required × K_correction(f)
     */
    correction = Model_GetCalibrationFactor(frequency_hz);
    required *= correction;

    /* 再次检查 */
    if (!FloatIsValid(required))
    {
        App_SetError(APP_ERROR_MODEL_CALCULATION);
        return HAL_ERROR;
    }

    *required_input_vpp = required;

    return HAL_OK;
}

/* ======================== 校准表管理 ======================== */

void Model_SetCalibrationTable(const FrequencyCorrection_t *table, uint32_t count)
{
    g_cal_table      = table;
    g_cal_table_size = count;
}

float Model_GetCalibrationFactor(uint32_t frequency_hz)
{
    if (g_cal_table == NULL)
    {
        return CAL_DEFAULT_GAIN_CORRECTION;
    }

    for (uint32_t i = 0U; i < g_cal_table_size; i++)
    {
        if (g_cal_table[i].frequency_hz == frequency_hz)
        {
            return g_cal_table[i].gain_correction;
        }
    }

    /* 未找到匹配频点, 返回默认值 1.0 */
    return CAL_DEFAULT_GAIN_CORRECTION;
}

/* ======================== 范围检查 ======================== */

bool Model_IsFrequencyValid(uint32_t frequency_hz)
{
    if ((frequency_hz < MODEL_FREQ_MIN_HZ) || (frequency_hz > MODEL_FREQ_MAX_HZ))
    {
        return false;
    }

    /*
     * 检查是否为 100Hz 的整数倍。
     * 使用容差而非直接取模，兼顾安全。
     */
    uint32_t remainder = frequency_hz % MODEL_FREQ_STEP_HZ;
    if (remainder != 0U)
    {
        return false;
    }

    return true;
}

bool Model_IsTargetVppValid(float target_vpp)
{
    if (!FloatIsValid(target_vpp))
    {
        return false;
    }

    if ((target_vpp < MODEL_TARGET_VPP_MIN - FLOAT_EPSILON) ||
        (target_vpp > MODEL_TARGET_VPP_MAX + FLOAT_EPSILON))
    {
        return false;
    }

    /*
     * 检查是否为 0.1V 步进的整数倍。
     * 由于浮点精度问题，使用容差。
     */
    float steps = target_vpp / MODEL_TARGET_VPP_STEP;
    float nearest = roundf(steps);
    float diff = fabsf(steps - nearest);

    /* 允许步进偏差在 1% 以内 */
    if (diff > 0.01f)
    {
        return false;
    }

    return true;
}
