/**
 * @file    fpga_comm.h
 * @brief   FPGA SPI 通信驱动 —— 命令帧组装、CRC8、收发、UPDATE管理
 * @note    与 app_config.h 紧密配合，所有硬件宏集中定义于 app_config.h
 */

#ifndef __FPGA_COMM_H
#define __FPGA_COMM_H

#ifdef __cplusplus
extern "C" {
#endif

#include "app_config.h"
#include "app_error.h"
#include <stdint.h>
#include <stdbool.h>

/* ======================== 帧格式常量 ======================== */
#define FPGA_FRAME_HEADER           0xA5U   /* 帧头 */
#define FPGA_FRAME_LENGTH           8U      /* 帧总字节数 */
#define FPGA_CRC_POLYNOMIAL         0x07U   /* CRC-8 多项式 */
#define FPGA_CRC_INIT               0x00U   /* CRC 初始值 */
#define FPGA_CRC_PAYLOAD_LENGTH     7U      /* CRC 计算覆盖 Byte0~Byte6 */

/* ======================== FPGA 命令字 ======================== */
#define FPGA_CMD_FTW                0x01U   /* 频率控制字 */
#define FPGA_CMD_AMP_A              0x02U   /* 通道 A 幅度 */
#define FPGA_CMD_AMP_B              0x03U   /* 通道 B 幅度 */
#define FPGA_CMD_CONTROL            0x04U   /* 控制寄存器 */
#define FPGA_CMD_PHASE              0x05U   /* 相位控制字 */
#define FPGA_CMD_CLEAR              0x06U   /* 清除/复位命令 */
#define FPGA_CMD_READ_STATE         0x80U   /* 读取 FPGA 状态 */

/* ======================== 控制寄存器位定义 ======================== */
#define FPGA_CTRL_OUTPUT_ENABLE     (1U << 0)  /* 输出使能 */
#define FPGA_CTRL_WAVE_SQUARE       (1U << 1)  /* 方波模式(默认正弦波，该位置1为方波) */
#define FPGA_CTRL_PHASE_CLEAR       (1U << 2)  /* 清除相位累加器 */
#define FPGA_CTRL_CHANNEL_A_EN      (1U << 3)  /* 通道 A 使能 */
#define FPGA_CTRL_CHANNEL_B_EN      (1U << 4)  /* 通道 B 使能 */

/* ======================== FPGA 状态寄存器位定义 ======================== */
#define FPGA_STATE_READY            (1U << 0)  /* FPGA 就绪 */
#define FPGA_STATE_MMCM_LOCKED      (1U << 1)  /* MMCM 锁定 */
#define FPGA_STATE_CRC_ERROR        (1U << 2)  /* CRC 错误 */
#define FPGA_STATE_COMMAND_ERROR    (1U << 3)  /* 命令错误 */
#define FPGA_STATE_OUTPUT_ENABLED   (1U << 4)  /* 输出已使能 */

/* ======================== 通道使能控制(用于宏映射) ======================== */
/*
 * 用户可通过以下宏定义切换 A、B 通道与高低量程的映射关系。
 * 默认: 通道A=高量程, 通道B=低量程。
 * 若硬件连接不同，修改此处宏即可。
 */
#define FPGA_CHANNEL_HIGH_RANGE     FPGA_CTRL_CHANNEL_A_EN
#define FPGA_CHANNEL_LOW_RANGE      FPGA_CTRL_CHANNEL_B_EN

/* ======================== 公开接口 ======================== */

/**
 * @brief  初始化 FPGA 通信
 * @note   配置 CS/UPDATE GPIO 默认电平，CS 拉高，UPDATE 拉低
 * @retval HAL_OK 成功, 其他值失败
 */
HAL_StatusTypeDef FPGA_Init(void);

/**
 * @brief  发送单个命令帧
 * @param  command  命令字 (FPGA_CMD_xxx)
 * @param  data     32 位数据载荷
 * @retval HAL_OK 成功, 其他值失败
 */
HAL_StatusTypeDef FPGA_WriteCommand(uint8_t command, uint32_t data);

/**
 * @brief  发送频率控制字
 * @param  ftw  32 位频率控制字
 * @retval HAL_OK 成功
 */
HAL_StatusTypeDef FPGA_WriteFTW(uint32_t ftw);

/**
 * @brief  发送通道 A 幅度字
 * @param  amplitude  16 位幅度 (0~65535)
 * @retval HAL_OK 成功
 */
HAL_StatusTypeDef FPGA_WriteAmplitudeA(uint16_t amplitude);

/**
 * @brief  发送通道 B 幅度字
 * @param  amplitude  16 位幅度 (0~65535)
 * @retval HAL_OK 成功
 */
HAL_StatusTypeDef FPGA_WriteAmplitudeB(uint16_t amplitude);

/**
 * @brief  发送控制寄存器
 * @param  control  控制字 (FPGA_CTRL_xxx 组合)
 * @retval HAL_OK 成功
 */
HAL_StatusTypeDef FPGA_WriteControl(uint8_t control);

/**
 * @brief  清除相位累加器
 * @note   先设置 PHASE_CLEAR 位, 发送 UPDATE, 再清除 PHASE_CLEAR 位, 再次 UPDATE
 * @retval HAL_OK 成功
 */
HAL_StatusTypeDef FPGA_ClearPhase(void);

/**
 * @brief  产生一次 UPDATE 高脉冲
 * @note   UPDATE 默认低，拉高后短暂保持再拉低，使 FPGA 影子寄存器生效
 * @retval HAL_OK 成功
 */
HAL_StatusTypeDef FPGA_ApplyUpdate(void);

/**
 * @brief  启用或关闭 FPGA 输出
 * @param  enable  true=使能输出, false=关闭输出
 * @note   发送控制寄存器后自动产生 UPDATE 脉冲
 * @retval HAL_OK 成功
 */
HAL_StatusTypeDef FPGA_EnableOutput(bool enable);

/**
 * @brief  读取 FPGA 状态寄存器
 * @param  state  输出: FPGA 状态字节 (FPGA_STATE_xxx 组合)
 * @retval HAL_OK 成功
 */
HAL_StatusTypeDef FPGA_ReadState(uint8_t *state);

/**
 * @brief  FPGA 通信自检
 * @note   发送 CLEAR 命令并读取状态，确认通信链路正常
 * @retval HAL_OK 自检通过, 其他值失败
 */
HAL_StatusTypeDef FPGA_CommunicationTest(void);

/**
 * @brief  获取当前 sequence 号
 * @retval 当前帧序号 (0~255 循环)
 */
uint8_t FPGA_GetSequence(void);

/**
 * @brief  获取 SPI 错误计数
 * @retval SPI 错误次数
 */
uint32_t FPGA_GetSPIErrorCount(void);

/**
 * @brief  清除 SPI 错误计数
 */
void FPGA_ClearSPIErrorCount(void);

/**
 * @brief  获取最近一次 SPI 错误码
 * @retval HAL 状态错误码
 */
HAL_StatusTypeDef FPGA_GetLastSPIError(void);

/**
 * @brief  等待 FPGA 就绪
 * @param  timeout_ms  超时时间 ms
 * @retval HAL_OK FPGA 就绪, HAL_TIMEOUT 超时
 */
HAL_StatusTypeDef FPGA_WaitReady(uint32_t timeout_ms);

/**
 * @brief  FPGA 硬件复位
 * @note   拉低 RESET_N 指定时间后释放
 */
void FPGA_HardwareReset(void);

#ifdef __cplusplus
}
#endif

#endif /* __FPGA_COMM_H */
