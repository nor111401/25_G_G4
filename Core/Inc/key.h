/**
 * @file    key.h
 * @brief   非阻塞按键扫描模块
 * @note    基于 1ms 系统节拍驱动, 不使用阻塞延时消抖
 */

#ifndef __KEY_H
#define __KEY_H

#ifdef __cplusplus
extern "C" {
#endif

#include "app_config.h"
#include <stdint.h>
#include <stdbool.h>

/* ======================== 按键 ID ======================== */
typedef enum
{
    KEY_ID_FREQ_UP     = 0,
    KEY_ID_FREQ_DOWN   = 1,
    KEY_ID_VOLT_UP     = 2,
    KEY_ID_START_STOP  = 3,
    KEY_ID_COUNT       = 4
} KeyId_t;

/* ======================== 按键事件 ======================== */
typedef enum
{
    KEY_EVENT_NONE        = 0,   /* 无事件 */
    KEY_EVENT_SHORT_PRESS,        /* 短按 (按下后释放) */
    KEY_EVENT_LONG_PRESS,         /* 长按首次触发 */
    KEY_EVENT_LONG_REPEAT,        /* 长按连续触发 */
} KeyEvent_t;

/* ======================== 接口 ======================== */

/**
 * @brief  初始化按键 GPIO 和扫描状态机
 */
void Key_Init(void);

/**
 * @brief  按键扫描任务 (每 1ms 调用一次, 由 SysTick 或定时器中断驱动)
 * @note   在主循环或定时器回调中调用, 不可在中断中做浮点/OLED刷新
 */
void Key_ScanTask(void);

/**
 * @brief  获取并清除按键事件
 * @param  key_id  输出: 产生事件的按键 ID
 * @retval 按键事件类型 (KEY_EVENT_NONE 表示无事件)
 */
KeyEvent_t Key_GetEvent(KeyId_t *key_id);

/**
 * @brief  检查指定按键当前是否被按下
 * @param  key_id  按键 ID
 * @retval true 按下, false 释放
 */
bool Key_IsPressed(KeyId_t key_id);

#ifdef __cplusplus
}
#endif

#endif /* __KEY_H */
