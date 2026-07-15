/**
 * @file    dds_control.c
 * @brief   DDS 频率控制字计算实现
 */

#include "dds_control.h"
#include <math.h>

/* =========================== FTW 计算 =========================== */

HAL_StatusTypeDef DDS_CalculateFTW(uint32_t frequency_hz, uint32_t *ftw)
{
    uint64_t temp;

    /* 参数检查 */
    if (ftw == NULL)
    {
        App_SetError(APP_ERROR_PARAMETER);
        return HAL_ERROR;
    }

    if (!DDS_IsFrequencyValid(frequency_hz))
    {
        App_SetError(APP_ERROR_PARAMETER);
        return HAL_ERROR;
    }

    /*
     * FTW = round( f_out × 2^32 / DDS_CLOCK_HZ )
     *
     * 使用 uint64_t 避免乘法溢出:
     *   temp = f_out × 2^32
     *   32位 × 2^32 → 最大约 1e6 × 4.3e9 ≈ 4.3e15 < 2^64(≈1.8e19) 安全
     */
    temp = (uint64_t)frequency_hz << DDS_PHASE_ACCUMULATOR_BITS;

    /*
     * 四舍五入: temp = temp / DDS_CLOCK_HZ
     *  + (DDS_CLOCK_HZ / 2) 实现四舍五入
     */
    temp = (temp + (DDS_CLOCK_HZ / 2ULL)) / DDS_CLOCK_HZ;

    /* 安全检查：不应超过 32 位 */
    if (temp > 0xFFFFFFFFULL)
    {
        App_SetError(APP_ERROR_INTERNAL);
        return HAL_ERROR;
    }

    *ftw = (uint32_t)temp;

    return HAL_OK;
}

/* =========================== 频率范围检查 =========================== */

bool DDS_IsFrequencyValid(uint32_t frequency_hz)
{
    return (frequency_hz >= DDS_FREQ_MIN_HZ) && (frequency_hz <= DDS_FREQ_MAX_HZ);
}
