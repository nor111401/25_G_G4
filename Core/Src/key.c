/**
 * @file    key.c
 * @brief   非阻塞按键扫描实现
 *
 * 状态机原理:
 *   每个按键维护一个状态机, 由 1ms 定时调用驱动。
 *   不使用 HAL_Delay 进行消抖。
 *
 * 状态转换:
 *   IDLE -> (检测到按下) -> DEBOUNCE_DOWN -> PRESSED
 *   PRESSED -> (计时达长按阈值) -> LONG_PRESS
 *   PRESSED -> (检测到释放) -> DEBOUNCE_UP -> IDLE (产生 SHORT_PRESS 事件)
 *   LONG_PRESS -> (计时达重复间隔) -> 产生 LONG_REPEAT 事件
 *   LONG_PRESS -> (检测到释放) -> DEBOUNCE_UP -> IDLE
 */

#include "key.h"

/* ======================== 每按键状态 ======================== */
typedef enum
{
    KEY_STATE_IDLE = 0,
    KEY_STATE_DEBOUNCE_DOWN,
    KEY_STATE_PRESSED,
    KEY_STATE_LONG_PRESS,
    KEY_STATE_DEBOUNCE_UP,
} KeyState_t;

typedef struct
{
    KeyState_t   state;
    uint32_t     timer;         /* 状态计时器 (ms) */
    bool         raw_state;     /* 当前去抖后的稳定状态 */
    bool         event_pending; /* 是否有未处理事件 */
    KeyEvent_t   event;         /* 待处理事件类型 */
} KeyChannel_t;

/* ======================== GPIO 读取函数指针表 ======================== */
typedef uint8_t (*KeyReadFunc_t)(void);

static uint8_t Key_Read_FreqUp(void)     { return (KEY_READ_FREQ_UP()    == (GPIO_PinState)KEY_PRESSED_LEVEL) ? 1U : 0U; }
static uint8_t Key_Read_FreqDown(void)   { return (KEY_READ_FREQ_DOWN()  == (GPIO_PinState)KEY_PRESSED_LEVEL) ? 1U : 0U; }
static uint8_t Key_Read_VoltUp(void)     { return (KEY_READ_VOLT_UP()    == (GPIO_PinState)KEY_PRESSED_LEVEL) ? 1U : 0U; }
static uint8_t Key_Read_StartStop(void)  { return (KEY_READ_START_STOP() == (GPIO_PinState)KEY_PRESSED_LEVEL) ? 1U : 0U; }

static const KeyReadFunc_t key_read_funcs[KEY_ID_COUNT] = {
    [KEY_ID_FREQ_UP]    = Key_Read_FreqUp,
    [KEY_ID_FREQ_DOWN]  = Key_Read_FreqDown,
    [KEY_ID_VOLT_UP]    = Key_Read_VoltUp,
    [KEY_ID_START_STOP] = Key_Read_StartStop,
};

/* ======================== 按键通道数组 ======================== */
static KeyChannel_t g_key_channels[KEY_ID_COUNT];

/* ======================== 初始化 ======================== */

void Key_Init(void)
{
    for (uint8_t i = 0U; i < KEY_ID_COUNT; i++)
    {
        g_key_channels[i].state         = KEY_STATE_IDLE;
        g_key_channels[i].timer         = 0U;
        g_key_channels[i].raw_state     = false;
        g_key_channels[i].event_pending = false;
        g_key_channels[i].event         = KEY_EVENT_NONE;
    }
}

/* ======================== 扫描任务 ======================== */

void Key_ScanTask(void)
{
    uint8_t raw;

    for (uint8_t i = 0U; i < KEY_ID_COUNT; i++)
    {
        KeyChannel_t *ch = &g_key_channels[i];

        /* 读取当前 GPIO 电平 */
        raw = key_read_funcs[i]();

        switch (ch->state)
        {
        case KEY_STATE_IDLE:
            if (raw != 0U)
            {
                ch->state = KEY_STATE_DEBOUNCE_DOWN;
                ch->timer = 0U;
            }
            break;

        case KEY_STATE_DEBOUNCE_DOWN:
            ch->timer++;
            if (ch->timer >= KEY_DEBOUNCE_MS)
            {
                if (raw != 0U)
                {
                    /* 确认按下 */
                    ch->raw_state = true;
                    ch->state     = KEY_STATE_PRESSED;
                    ch->timer     = 0U;
                }
                else
                {
                    /* 抖动, 回到 IDLE */
                    ch->state = KEY_STATE_IDLE;
                }
            }
            break;

        case KEY_STATE_PRESSED:
            ch->timer++;

            if (raw == 0U)
            {
                /* 释放: 产生短按事件 */
                ch->event         = KEY_EVENT_SHORT_PRESS;
                ch->event_pending = true;
                ch->state         = KEY_STATE_DEBOUNCE_UP;
                ch->timer         = 0U;
            }
            else if (ch->timer >= KEY_LONG_PRESS_MS)
            {
                /* 长按首次触发 */
                ch->event         = KEY_EVENT_LONG_PRESS;
                ch->event_pending = true;
                ch->state         = KEY_STATE_LONG_PRESS;
                ch->timer         = 0U;
            }
            break;

        case KEY_STATE_LONG_PRESS:
            ch->timer++;

            if (raw == 0U)
            {
                /* 长按后释放, 不产生额外事件 */
                ch->event_pending = false;
                ch->state         = KEY_STATE_DEBOUNCE_UP;
                ch->timer         = 0U;
            }
            else if (ch->timer >= KEY_REPEAT_MS)
            {
                /* 长按连续触发 */
                ch->event         = KEY_EVENT_LONG_REPEAT;
                ch->event_pending = true;
                ch->timer         = 0U;
            }
            break;

        case KEY_STATE_DEBOUNCE_UP:
            ch->timer++;
            if (ch->timer >= KEY_DEBOUNCE_MS)
            {
                if (raw == 0U)
                {
                    /* 确认释放 */
                    ch->raw_state = false;
                    ch->state     = KEY_STATE_IDLE;
                }
                else
                {
                    /* 仍在按下, 回到 PRESSED */
                    ch->state = KEY_STATE_PRESSED;
                }
            }
            break;

        default:
            ch->state = KEY_STATE_IDLE;
            break;
        }
    }
}

/* ======================== 事件获取 ======================== */

KeyEvent_t Key_GetEvent(KeyId_t *key_id)
{
    if (key_id == NULL)
    {
        return KEY_EVENT_NONE;
    }

    for (uint8_t i = 0U; i < KEY_ID_COUNT; i++)
    {
        if (g_key_channels[i].event_pending)
        {
            g_key_channels[i].event_pending = false;
            *key_id = (KeyId_t)i;
            return g_key_channels[i].event;
        }
    }

    return KEY_EVENT_NONE;
}

/* ======================== 按下状态 ======================== */

bool Key_IsPressed(KeyId_t key_id)
{
    if (key_id >= KEY_ID_COUNT)
    {
        return false;
    }

    return g_key_channels[key_id].raw_state;
}
