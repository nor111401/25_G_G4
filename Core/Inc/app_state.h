/**
 * @file    app_state.h
 * @brief   系统状态机 —— 高层业务逻辑协调 (单通道简化版)
 */

#ifndef __APP_STATE_H
#define __APP_STATE_H

#ifdef __cplusplus
extern "C" {
#endif

#include "app_config.h"
#include "app_error.h"
#include "output_range.h"
#include <stdint.h>
#include <stdbool.h>

/* ======================== 系统状态枚举 ======================== */
typedef enum
{
    SYSTEM_STATE_INIT        = 0,
    SYSTEM_STATE_FPGA_CHECK,
    SYSTEM_STATE_READY,
    SYSTEM_STATE_CONFIGURING,
    SYSTEM_STATE_RUNNING,
    SYSTEM_STATE_STOPPED,
    SYSTEM_STATE_ERROR
} SystemState_t;

/* ======================== 系统运行参数 ======================== */
typedef struct
{
    uint32_t     frequency_hz;
    float        target_output_vpp;
    float        required_input_vpp;
    uint16_t     amplitude_word;
    uint32_t     ftw;
    bool         output_enabled;
    uint32_t     fpga_status_errors;
} SystemParams_t;

/* ======================== 接口 ======================== */

HAL_StatusTypeDef System_Init(void);
void System_Task(void);

HAL_StatusTypeDef System_SetModelOutput(uint32_t frequency_hz, float target_output_vpp);
HAL_StatusTypeDef System_StartOutput(void);
HAL_StatusTypeDef System_StopOutput(void);

SystemState_t System_GetState(void);
const char *System_StateToString(SystemState_t state);
const SystemParams_t *System_GetParams(void);
OutputCalibration_t *System_GetCalibration(void);
HAL_StatusTypeDef System_RecoverFromError(void);
uint32_t System_GetFPGAStatusErrors(void);

#ifdef __cplusplus
}
#endif

#endif /* __APP_STATE_H */
