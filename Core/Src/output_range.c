/**
 * @file    output_range.c
 * @brief   输出幅度控制字计算实现 (单通道)
 */

#include "output_range.h"
#include <math.h>

static inline bool FloatIsValid(float value)
{
    return !(isnan(value) || isinf(value));
}

/* ======================== 幅度计算 (单通道) ======================== */

HAL_StatusTypeDef Output_CalculateAmplitude(
    float required_vpp,
    const OutputCalibration_t *calibration,
    uint16_t *amplitude_word)
{
    if ((calibration == NULL) || (amplitude_word == NULL))
    {
        App_SetError(APP_ERROR_PARAMETER);
        return HAL_ERROR;
    }

    if (!FloatIsValid(required_vpp) || required_vpp < 0.0f)
    {
        App_SetError(APP_ERROR_PARAMETER);
        return HAL_ERROR;
    }

    float full_scale = calibration->full_scale_vpp;

    /* 0Vpp 直接返回 0 */
    if (required_vpp < FLOAT_EPSILON)
    {
        *amplitude_word = 0U;
        return HAL_OK;
    }

    /* 检查是否超出量程 */
    if (required_vpp > full_scale + FLOAT_EPSILON)
    {
        App_SetError(APP_ERROR_OUTPUT_RANGE);
        return HAL_ERROR;
    }

    /* amp = round(required / full_scale × 65535) */
    float amp_float = (required_vpp / full_scale) * 65535.0f + 0.5f;

    if (amp_float > 65535.0f) amp_float = 65535.0f;
    if (amp_float < 0.0f)     amp_float = 0.0f;

    *amplitude_word = (uint16_t)amp_float;
    return HAL_OK;
}

float Output_GetFullScaleVpp(const OutputCalibration_t *calibration)
{
    return (calibration != NULL) ? calibration->full_scale_vpp : 0.0f;
}

bool Output_IsVppInRange(float required_vpp, const OutputCalibration_t *calibration)
{
    if (calibration == NULL || !FloatIsValid(required_vpp) || required_vpp < 0.0f)
        return false;
    return (required_vpp <= calibration->full_scale_vpp + FLOAT_EPSILON);
}

float Output_AmplitudeToVpp(uint16_t amplitude_word, float full_scale_vpp)
{
    if (!FloatIsValid(full_scale_vpp) || full_scale_vpp < 0.0f)
        return 0.0f;
    return (float)amplitude_word / 65535.0f * full_scale_vpp;
}
