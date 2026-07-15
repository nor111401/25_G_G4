/**
 * @file    app_error.h
 * @brief   应用层错误码定义与错误管理
 */

#ifndef __APP_ERROR_H
#define __APP_ERROR_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/* =========================== 错误码枚举 =========================== */
typedef enum
{
    APP_OK = 0,                       /* 无错误 */
    APP_ERROR_PARAMETER,             /* 参数非法(空指针/越界/NaN等) */
    APP_ERROR_SPI,                    /* SPI 通信错误 */
    APP_ERROR_TIMEOUT,                /* 超时 */
    APP_ERROR_FPGA_NOT_READY,         /* FPGA 未就绪 */
    APP_ERROR_FPGA_MMCM_UNLOCKED,     /* FPGA MMCM 未锁定 */
    APP_ERROR_OUTPUT_RANGE,           /* 输出电压超出量程 */
    APP_ERROR_MODEL_CALCULATION,      /* 模型计算错误(除零等) */
    APP_ERROR_CRC,                    /* CRC 校验错误 */
    APP_ERROR_INTERNAL,               /* 内部逻辑错误 */
    APP_ERROR_COUNT                    /* 错误类型总数, 非有效错误码 */
} AppError_t;

/* ======================== 错误管理接口 ======================== */

/**
 * @brief  获取最近一次错误码
 * @retval AppError_t 错误码
 */
AppError_t App_GetLastError(void);

/**
 * @brief  清除错误状态
 */
void App_ClearError(void);

/**
 * @brief  设置当前错误码
 * @param  error 错误码
 */
void App_SetError(AppError_t error);

/**
 * @brief  将错误码转换为可读字符串
 * @param  error 错误码
 * @retval 错误描述字符串指针
 */
const char *App_ErrorToString(AppError_t error);

#ifdef __cplusplus
}
#endif

#endif /* __APP_ERROR_H */
