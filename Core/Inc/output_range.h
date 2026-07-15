/**
 * @file    output_range.h
 * @brief   输出幅度控制字计算 (简化为单通道)
 */

#ifndef __OUTPUT_RANGE_H
#define __OUTPUT_RANGE_H

#ifdef __cplusplus
extern "C" {
#endif

#include "app_config.h"
#include "app_error.h"
#include <stdint.h>
#include <stdbool.h>

/* ======================== 校准结构 (单通道) ======================== */
typedef struct
{
    float full_scale_vpp;    /* 输出满量程 Vpp */
} OutputCalibration_t;

/* ======================== 默认校准参数 ======================== */
#define OUTPUT_CAL_DEFAULT {                          \
    .full_scale_vpp = CAL_DEFAULT_FULL_SCALE_VPP      \
}

/* ======================== 接口 ======================== */

HAL_StatusTypeDef Output_CalculateAmplitude(
    float required_vpp,
    const OutputCalibration_t *calibration,
    uint16_t *amplitude_word);

float Output_GetFullScaleVpp(const OutputCalibration_t *calibration);

bool Output_IsVppInRange(float required_vpp, const OutputCalibration_t *calibration);

float Output_AmplitudeToVpp(uint16_t amplitude_word, float full_scale_vpp);

#ifdef __cplusplus
}
#endif

#endif /* __OUTPUT_RANGE_H */
