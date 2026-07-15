/**
 * @file    app_config.h
 * @brief   应用配置总头文件 —— 所有硬件参数、宏定义、引脚映射集中管理
 * @note    用户根据实际硬件修改此文件中的引脚定义和参数
 */

#ifndef __APP_CONFIG_H
#define __APP_CONFIG_H

#ifdef __cplusplus
extern "C" {
#endif

/* ============================== 包含 ============================== */
#include "main.h"
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/* ======================== 系统时钟 ======================== */
#define SYSTEM_CLOCK_HZ             170000000UL   /* HCLK, 供参考 */
#define DDS_CLOCK_HZ                125000000UL   /* FPGA DDS 时钟 125MHz */
#define DDS_PHASE_ACCUMULATOR_BITS  32U           /* 相位累加器位宽 */

/* ======================== SPI 通信配置 ======================== */
#define FPGA_SPI_HANDLE             hspi1         /* SPI 句柄，需要与 CubeMX 生成的句柄名一致 */
#define FPGA_SPI_TIMEOUT_MS         50U           /* SPI 传输超时 ms */
#define FPGA_SPI_RETRY_COUNT        2U            /* SPI 失败重试次数 */
#define FPGA_SPI_SPEED_HZ           8000000UL     /* 目标 SPI 速率 8MHz */

/* ======================== FPGA GPIO 引脚定义 ======================== */
/*
 * 用户需要在 CubeMX 中配置以下 GPIO 并在此处修改引脚宏：
 *
 * FPGA_CS_N     -> GPIO 输出, 推挽, 默认高电平, 无上下拉, 标签: FPGA_CS_N
 * FPGA_UPDATE   -> GPIO 输出, 推挽, 默认低电平, 无上下拉, 标签: FPGA_UPDATE
 * FPGA_RESET_N  -> GPIO 输出, 推挽, 默认高电平, 无上下拉, 标签: FPGA_RESET_N (可选)
 * FPGA_READY    -> GPIO 输入, 无上下拉(或下拉), 标签: FPGA_READY (可选)
 *
 * 示例使用 GPIOB:
 */
#define FPGA_CS_N_PORT              GPIOB
#define FPGA_CS_N_PIN               GPIO_PIN_0
#define FPGA_UPDATE_PORT            GPIOB
#define FPGA_UPDATE_PIN             GPIO_PIN_1
#define FPGA_RESET_N_PORT           GPIOB          /* 如不使用，通过下面宏关闭 */
#define FPGA_RESET_N_PIN            GPIO_PIN_8
#define FPGA_READY_PORT             GPIOB          /* 如不使用，通过下面宏关闭 */
#define FPGA_READY_PIN              GPIO_PIN_9

/* FPGA 可选功能开关: 设为 0 禁用, 1 启用 */
#define FPGA_USE_RESET              1U
#define FPGA_USE_READY              1U

/* FPGA_RESET 脉冲宽度 ms */
#define FPGA_RESET_PULSE_MS         10U

/* UPDATE 脉冲宽度 (通过简单延时实现，后续可改用定时器) */
#define FPGA_UPDATE_PULSE_US        1U

/* ======================== 输出通道配置 (单通道) ======================== */
/*
 * 单通道输出: 仅使用通道 A，无需继电器切换。
 * 输出满量程通过下方 CAL_DEFAULT_FULL_SCALE_VPP 设定。
 */
#define OUTPUT_FULL_SCALE_VPP       5.0f     /* 输出满量程 Vpp (由外部放大器决定) */

/* ======================== 按键 GPIO ======================== */
/*
 * 4 个独立按键, CubeMX 中配置为输入(带上拉或下拉按实际电路)
 * KEY_FREQ_UP, KEY_FREQ_DOWN, KEY_VOLT_UP, KEY_START_STOP
 */
#define KEY_FREQ_UP_PORT            GPIOA
#define KEY_FREQ_UP_PIN             GPIO_PIN_0
#define KEY_FREQ_DOWN_PORT          GPIOA
#define KEY_FREQ_DOWN_PIN           GPIO_PIN_1
#define KEY_VOLT_UP_PORT            GPIOA
#define KEY_VOLT_UP_PIN             GPIO_PIN_2
#define KEY_START_STOP_PORT         GPIOA
#define KEY_START_STOP_PIN          GPIO_PIN_3

/* 按键按下电平: 1 = 按下为高(上拉电路), 0 = 按下为低(下拉电路) */
#define KEY_PRESSED_LEVEL           0U

/* 按键消抖/长按参数 (单位: ms, 由 1ms tick 驱动) */
#define KEY_DEBOUNCE_MS             30U
#define KEY_LONG_PRESS_MS           1000U
#define KEY_REPEAT_MS               200U   /* 长按连续触发间隔 */
#define KEY_REPEAT_START_MS         600U   /* 长按开始连续触发前的延迟 */

/* ======================== 按键功能配置 ======================== */
/* 频率范围 (Hz) */
#define FREQ_MIN_HZ                 100U
#define FREQ_MAX_HZ                 3000U
#define FREQ_STEP_HZ                100U

/* 目标电压范围 (Vpp) */
#define TARGET_VPP_MIN              1.0f
#define TARGET_VPP_MAX              2.0f
#define TARGET_VPP_STEP             0.1f

/* 电压切换模式: 0 = 上下限限制(不下拉), 1 = 超过上限后回到下限 */
#define VOLTAGE_WRAP_MODE           0U

/* ======================== OLED 显示配置 ======================== */
/*
 * OLED 使用 I2C 接口, CubeMX 配置:
 * I2C 外设, 推荐 I2C1, Fast Mode 400kHz
 */
#define OLED_I2C_HANDLE             hi2c1
#define OLED_I2C_ADDRESS            (0x3C << 1)  /* 7位地址左移1位适配 HAL */
#define OLED_I2C_TIMEOUT_MS         10U
#define OLED_REFRESH_MS             100U          /* 显示刷新周期 ms */

/* ======================== 输出校准默认值 ======================== */
/* 单通道输出，full_scale_vpp 根据实际放大器增益设定 */
#define CAL_DEFAULT_FULL_SCALE_VPP     OUTPUT_FULL_SCALE_VPP

/* ======================== 默认输出配置 ======================== */
#define DEFAULT_FREQUENCY_HZ        1000U
#define DEFAULT_TARGET_VPP          1.0f
#define DEFAULT_OUTPUT_ENABLED      false

/* ======================== 模型频点校准默认值 ======================== */
/* 初始所有频点校正系数 = 1.0 */
#define CAL_DEFAULT_GAIN_CORRECTION 1.0f

/* ======================== 浮点容差 ======================== */
#define FLOAT_EPSILON               1e-6f

/* ======================== 安全限制 ======================== */
#define MAX_ERROR_COUNT_SPI         5U    /* SPI 连续错误达到此值进入 ERROR 状态 */
#define MAX_ERROR_COUNT_FPGA        3U    /* FPGA 状态异常次数达到此值进入 ERROR 状态 */

/* ======================== GPIO 操作宏 ======================== */
#define FPGA_CS_LOW()    HAL_GPIO_WritePin(FPGA_CS_N_PORT, FPGA_CS_N_PIN, GPIO_PIN_RESET)
#define FPGA_CS_HIGH()   HAL_GPIO_WritePin(FPGA_CS_N_PORT, FPGA_CS_N_PIN, GPIO_PIN_SET)

#define FPGA_UPDATE_LOW()   HAL_GPIO_WritePin(FPGA_UPDATE_PORT, FPGA_UPDATE_PIN, GPIO_PIN_RESET)
#define FPGA_UPDATE_HIGH()  HAL_GPIO_WritePin(FPGA_UPDATE_PORT, FPGA_UPDATE_PIN, GPIO_PIN_SET)

#if (FPGA_USE_RESET == 1U)
#define FPGA_RESET_LOW()   HAL_GPIO_WritePin(FPGA_RESET_N_PORT, FPGA_RESET_N_PIN, GPIO_PIN_RESET)
#define FPGA_RESET_HIGH()  HAL_GPIO_WritePin(FPGA_RESET_N_PORT, FPGA_RESET_N_PIN, GPIO_PIN_SET)
#endif

#if (FPGA_USE_READY == 1U)
#define FPGA_READY_READ()  HAL_GPIO_ReadPin(FPGA_READY_PORT, FPGA_READY_PIN)
#endif

/* 按键读取 */
#define KEY_READ_FREQ_UP()       HAL_GPIO_ReadPin(KEY_FREQ_UP_PORT, KEY_FREQ_UP_PIN)
#define KEY_READ_FREQ_DOWN()     HAL_GPIO_ReadPin(KEY_FREQ_DOWN_PORT, KEY_FREQ_DOWN_PIN)
#define KEY_READ_VOLT_UP()       HAL_GPIO_ReadPin(KEY_VOLT_UP_PORT, KEY_VOLT_UP_PIN)
#define KEY_READ_START_STOP()    HAL_GPIO_ReadPin(KEY_START_STOP_PORT, KEY_START_STOP_PIN)

#ifdef __cplusplus
}
#endif

#endif /* __APP_CONFIG_H */
