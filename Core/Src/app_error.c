/**
 * @file    app_error.c
 * @brief   应用层错误管理实现
 */

#include "app_error.h"

/* =========================== 静态变量 =========================== */
static AppError_t g_last_error = APP_OK;

/* ======================== 错误信息表 ======================== */
static const char *const error_strings[] = {
    [APP_OK]                        = "OK",
    [APP_ERROR_PARAMETER]           = "Parameter Error",
    [APP_ERROR_SPI]                 = "SPI Error",
    [APP_ERROR_TIMEOUT]             = "Timeout",
    [APP_ERROR_FPGA_NOT_READY]      = "FPGA Not Ready",
    [APP_ERROR_FPGA_MMCM_UNLOCKED]  = "FPGA MMCM Unlocked",
    [APP_ERROR_OUTPUT_RANGE]        = "Output Range Error",
    [APP_ERROR_MODEL_CALCULATION]   = "Model Calculation Error",
    [APP_ERROR_CRC]                 = "CRC Error",
    [APP_ERROR_INTERNAL]            = "Internal Error",
};

/* ======================== 接口实现 ======================== */

AppError_t App_GetLastError(void)
{
    return g_last_error;
}

void App_ClearError(void)
{
    g_last_error = APP_OK;
}

void App_SetError(AppError_t error)
{
    if (error < APP_ERROR_COUNT)
    {
        g_last_error = error;
    }
}

const char *App_ErrorToString(AppError_t error)
{
    if (error < APP_ERROR_COUNT)
    {
        return error_strings[error];
    }
    return "Unknown Error";
}
