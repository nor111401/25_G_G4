/**
 * @file    display.h
 * @brief   OLED 显示接口适配层
 * @note    将 OLED 驱动与业务逻辑分离。
 *          用户需提供底层 SSD1306 I2C 驱动函数, 或使用第三方库。
 *          本模块只定义统一显示接口。
 */

#ifndef __DISPLAY_H
#define __DISPLAY_H

#ifdef __cplusplus
extern "C" {
#endif

#include "app_config.h"
#include "app_state.h"
#include <stdint.h>
#include <stdbool.h>

/* ======================== 适配层接口 ======================== */

/**
 * @brief  初始化 OLED 显示
 * @note   内部调用用户提供的 OLED 初始化函数
 * @retval HAL_OK 成功
 */
HAL_StatusTypeDef Display_Init(void);

/**
 * @brief  刷新显示内容
 * @param  params  系统当前运行参数
 * @param  state   系统当前状态
 * @param  fpga_ok FPGA 通信是否正常
 * @note   应在主循环中周期性调用, 不在中断中调用
 */
void Display_Update(const SystemParams_t *params, SystemState_t state, bool fpga_ok);

/**
 * @brief  显示启动画面或自定义消息
 * @param  line1  第1行文字 (最多16字符)
 * @param  line2  第2行文字
 */
void Display_ShowMessage(const char *line1, const char *line2);

/**
 * @brief  清除显示
 */
void Display_Clear(void);

/* ================================================================ */
/* 用户需要实现的底层 OLED 驱动函数                                   */
/* 如果用户已有 SSD1306 库, 请在 display.c 中完成适配               */
/* ================================================================ */

/**
 * @brief  底层: 向 OLED 发送命令字节
 * @param  cmd  命令字节
 */
void OLED_WriteCommand(uint8_t cmd);

/**
 * @brief  底层: 向 OLED 发送数据字节
 * @param  data  数据字节
 */
void OLED_WriteData(uint8_t data);

/**
 * @brief  底层: 向 OLED 发送多字节数据
 * @param  data  数据缓冲区
 * @param  len   数据长度
 */
void OLED_WriteDataMulti(const uint8_t *data, uint16_t len);

/**
 * @brief  底层: 设置 OLED 显示位置
 * @param  page   页地址 (0~7, SSD1306 128x64 = 8 pages)
 * @param  column 列地址 (0~127)
 */
void OLED_SetCursor(uint8_t page, uint8_t column);

#ifdef __cplusplus
}
#endif

#endif /* __DISPLAY_H */
