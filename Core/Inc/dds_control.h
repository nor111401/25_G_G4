/**
 * @file    dds_control.h
 * @brief   DDS 频率控制字计算
 */

#ifndef __DDS_CONTROL_H
#define __DDS_CONTROL_H

#ifdef __cplusplus
extern "C" {
#endif

#include "app_config.h"
#include "app_error.h"
#include <stdint.h>

/* ======================== DDS 参数 ======================== */
/* 频率范围 */
#define DDS_FREQ_MIN_HZ     100U       /* 最低输出频率 */
#define DDS_FREQ_MAX_HZ     1000000U   /* 最高输出频率 (1MHz) */

/* ======================== 接口 ======================== */

/**
 * @brief  计算 DDS 频率控制字
 * @param  frequency_hz  目标频率 (Hz)
 * @param  ftw           输出: 32位频率控制字
 * @retval HAL_OK 成功, 其他值失败(频率超出范围)
 *
 * 公式:
 *   FTW = round( f_out × 2^32 / DDS_CLOCK_HZ )
 *
 * 内部使用 uint64_t 避免溢出, 四舍五入。
 */
HAL_StatusTypeDef DDS_CalculateFTW(uint32_t frequency_hz, uint32_t *ftw);

/**
 * @brief  检查频率是否在 DDS 允许范围内
 * @param  frequency_hz  待检查频率 (Hz)
 * @retval true 合法, false 超出范围
 */
bool DDS_IsFrequencyValid(uint32_t frequency_hz);

#ifdef __cplusplus
}
#endif

#endif /* __DDS_CONTROL_H */
