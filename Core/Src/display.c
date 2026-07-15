/**
 * @file    display.c
 * @brief   OLED 显示实现 —— SSD1306 I2C 驱动 + 5x7 字体 + 格式化显示
 *
 * 基于 SSD1306 128x64 OLED，I2C 接口。
 * 包含完整 ASCII 5x7 字体（96 字符，32~126）。
 */

#include "display.h"
#include "fpga_comm.h"
#include <string.h>
#include <stdio.h>

/* ======================== SSD1306 常量 ======================== */
#define SSD1306_WIDTH           128U
#define SSD1306_HEIGHT          64U
#define SSD1306_PAGES           8U
#define SSD1306_COLS            128U

/* I2C 控制字节 */
#define OLED_CTRL_CMD           0x00U   /* 命令模式 */
#define OLED_CTRL_DATA          0x40U   /* 数据模式 */

/* ======================== 显示缓冲区 ======================== */
static uint8_t g_display_buffer[SSD1306_PAGES][SSD1306_COLS];

/* ======================== 完整 5x7 字体 (ASCII 32~126, 共 95 字符) ======================== */
/*
 * 每个字符 5 列宽，高位在上。
 * 字符间距由调用者处理（每字符占 6 列：5 列字模 + 1 列空白）。
 */
static const uint8_t font_5x7[95][5] = {
    /* 32 ' ' */ {0x00, 0x00, 0x00, 0x00, 0x00},
    /* 33 '!' */ {0x00, 0x00, 0x5F, 0x00, 0x00},
    /* 34 '"' */ {0x00, 0x07, 0x00, 0x07, 0x00},
    /* 35 '#' */ {0x14, 0x7F, 0x14, 0x7F, 0x14},
    /* 36 '$' */ {0x24, 0x2A, 0x7F, 0x2A, 0x12},
    /* 37 '%' */ {0x23, 0x13, 0x08, 0x64, 0x62},
    /* 38 '&' */ {0x36, 0x49, 0x55, 0x22, 0x50},
    /* 39 ''' */ {0x00, 0x05, 0x03, 0x00, 0x00},
    /* 40 '(' */ {0x00, 0x1C, 0x22, 0x41, 0x00},
    /* 41 ')' */ {0x00, 0x41, 0x22, 0x1C, 0x00},
    /* 42 '*' */ {0x08, 0x2A, 0x1C, 0x2A, 0x08},
    /* 43 '+' */ {0x08, 0x08, 0x3E, 0x08, 0x08},
    /* 44 ',' */ {0x00, 0x50, 0x30, 0x00, 0x00},
    /* 45 '-' */ {0x08, 0x08, 0x08, 0x08, 0x08},
    /* 46 '.' */ {0x00, 0x60, 0x60, 0x00, 0x00},
    /* 47 '/' */ {0x20, 0x10, 0x08, 0x04, 0x02},
    /* 48 '0' */ {0x3E, 0x51, 0x49, 0x45, 0x3E},
    /* 49 '1' */ {0x00, 0x42, 0x7F, 0x40, 0x00},
    /* 50 '2' */ {0x42, 0x61, 0x51, 0x49, 0x46},
    /* 51 '3' */ {0x21, 0x41, 0x45, 0x4B, 0x31},
    /* 52 '4' */ {0x18, 0x14, 0x12, 0x7F, 0x10},
    /* 53 '5' */ {0x27, 0x45, 0x45, 0x45, 0x39},
    /* 54 '6' */ {0x3C, 0x4A, 0x49, 0x49, 0x30},
    /* 55 '7' */ {0x01, 0x71, 0x09, 0x05, 0x03},
    /* 56 '8' */ {0x36, 0x49, 0x49, 0x49, 0x36},
    /* 57 '9' */ {0x06, 0x49, 0x49, 0x29, 0x1E},
    /* 58 ':' */ {0x00, 0x36, 0x36, 0x00, 0x00},
    /* 59 ';' */ {0x00, 0x56, 0x36, 0x00, 0x00},
    /* 60 '<' */ {0x00, 0x08, 0x14, 0x22, 0x41},
    /* 61 '=' */ {0x14, 0x14, 0x14, 0x14, 0x14},
    /* 62 '>' */ {0x41, 0x22, 0x14, 0x08, 0x00},
    /* 63 '?' */ {0x02, 0x01, 0x51, 0x09, 0x06},
    /* 64 '@' */ {0x32, 0x49, 0x79, 0x41, 0x3E},
    /* 65 'A' */ {0x7E, 0x11, 0x11, 0x11, 0x7E},
    /* 66 'B' */ {0x7F, 0x49, 0x49, 0x49, 0x36},
    /* 67 'C' */ {0x3E, 0x41, 0x41, 0x41, 0x22},
    /* 68 'D' */ {0x7F, 0x41, 0x41, 0x22, 0x1C},
    /* 69 'E' */ {0x7F, 0x49, 0x49, 0x49, 0x41},
    /* 70 'F' */ {0x7F, 0x09, 0x09, 0x01, 0x01},
    /* 71 'G' */ {0x3E, 0x41, 0x41, 0x51, 0x32},
    /* 72 'H' */ {0x7F, 0x08, 0x08, 0x08, 0x7F},
    /* 73 'I' */ {0x00, 0x41, 0x7F, 0x41, 0x00},
    /* 74 'J' */ {0x20, 0x40, 0x41, 0x3F, 0x01},
    /* 75 'K' */ {0x7F, 0x08, 0x14, 0x22, 0x41},
    /* 76 'L' */ {0x7F, 0x40, 0x40, 0x40, 0x40},
    /* 77 'M' */ {0x7F, 0x02, 0x04, 0x02, 0x7F},
    /* 78 'N' */ {0x7F, 0x04, 0x08, 0x10, 0x7F},
    /* 79 'O' */ {0x3E, 0x41, 0x41, 0x41, 0x3E},
    /* 80 'P' */ {0x7F, 0x09, 0x09, 0x09, 0x06},
    /* 81 'Q' */ {0x3E, 0x41, 0x51, 0x21, 0x5E},
    /* 82 'R' */ {0x7F, 0x09, 0x19, 0x29, 0x46},
    /* 83 'S' */ {0x46, 0x49, 0x49, 0x49, 0x31},
    /* 84 'T' */ {0x01, 0x01, 0x7F, 0x01, 0x01},
    /* 85 'U' */ {0x3F, 0x40, 0x40, 0x40, 0x3F},
    /* 86 'V' */ {0x1F, 0x20, 0x40, 0x20, 0x1F},
    /* 87 'W' */ {0x7F, 0x20, 0x18, 0x20, 0x7F},
    /* 88 'X' */ {0x63, 0x14, 0x08, 0x14, 0x63},
    /* 89 'Y' */ {0x03, 0x04, 0x78, 0x04, 0x03},
    /* 90 'Z' */ {0x61, 0x51, 0x49, 0x45, 0x43},
    /* 91 '[' */ {0x00, 0x00, 0x7F, 0x41, 0x41},
    /* 92 '\' */ {0x02, 0x04, 0x08, 0x10, 0x20},
    /* 93 ']' */ {0x41, 0x41, 0x7F, 0x00, 0x00},
    /* 94 '^' */ {0x04, 0x02, 0x01, 0x02, 0x04},
    /* 95 '_' */ {0x40, 0x40, 0x40, 0x40, 0x40},
    /* 96 '`' */ {0x00, 0x01, 0x02, 0x04, 0x00},
    /* 97 'a' */ {0x20, 0x54, 0x54, 0x54, 0x78},
    /* 98 'b' */ {0x7F, 0x48, 0x44, 0x44, 0x38},
    /* 99 'c' */ {0x38, 0x44, 0x44, 0x44, 0x20},
    /* 100 'd' */ {0x38, 0x44, 0x44, 0x48, 0x7F},
    /* 101 'e' */ {0x38, 0x54, 0x54, 0x54, 0x18},
    /* 102 'f' */ {0x08, 0x7E, 0x09, 0x01, 0x02},
    /* 103 'g' */ {0x08, 0x14, 0x54, 0x54, 0x3C},
    /* 104 'h' */ {0x7F, 0x08, 0x04, 0x04, 0x78},
    /* 105 'i' */ {0x00, 0x44, 0x7D, 0x40, 0x00},
    /* 106 'j' */ {0x20, 0x40, 0x44, 0x3D, 0x00},
    /* 107 'k' */ {0x00, 0x7F, 0x10, 0x28, 0x44},
    /* 108 'l' */ {0x00, 0x41, 0x7F, 0x40, 0x00},
    /* 109 'm' */ {0x7C, 0x04, 0x18, 0x04, 0x78},
    /* 110 'n' */ {0x7C, 0x08, 0x04, 0x04, 0x78},
    /* 111 'o' */ {0x38, 0x44, 0x44, 0x44, 0x38},
    /* 112 'p' */ {0x7C, 0x14, 0x14, 0x14, 0x08},
    /* 113 'q' */ {0x08, 0x14, 0x14, 0x18, 0x7C},
    /* 114 'r' */ {0x7C, 0x08, 0x04, 0x04, 0x08},
    /* 115 's' */ {0x48, 0x54, 0x54, 0x54, 0x20},
    /* 116 't' */ {0x04, 0x3F, 0x44, 0x40, 0x20},
    /* 117 'u' */ {0x3C, 0x40, 0x40, 0x20, 0x7C},
    /* 118 'v' */ {0x1C, 0x20, 0x40, 0x20, 0x1C},
    /* 119 'w' */ {0x3C, 0x40, 0x30, 0x40, 0x3C},
    /* 120 'x' */ {0x44, 0x28, 0x10, 0x28, 0x44},
    /* 121 'y' */ {0x0C, 0x50, 0x50, 0x50, 0x3C},
    /* 122 'z' */ {0x44, 0x64, 0x54, 0x4C, 0x44},
    /* 123 '{' */ {0x00, 0x08, 0x36, 0x41, 0x00},
    /* 124 '|' */ {0x00, 0x00, 0x7F, 0x00, 0x00},
    /* 125 '}' */ {0x00, 0x41, 0x36, 0x08, 0x00},
    /* 126 '~' */ {0x08, 0x04, 0x08, 0x10, 0x08},
};

/* ======================== 底层 I2C 通信 ======================== */

/**
 * @brief  向 SSD1306 发送命令字节
 */
void OLED_WriteCommand(uint8_t cmd)
{
    uint8_t buf[2] = {OLED_CTRL_CMD, cmd};
    HAL_I2C_Master_Transmit(&OLED_I2C_HANDLE, OLED_I2C_ADDRESS,
                            buf, 2U, OLED_I2C_TIMEOUT_MS);
}

/**
 * @brief  向 SSD1306 发送单个数据字节
 */
void OLED_WriteData(uint8_t data)
{
    uint8_t buf[2] = {OLED_CTRL_DATA, data};
    HAL_I2C_Master_Transmit(&OLED_I2C_HANDLE, OLED_I2C_ADDRESS,
                            buf, 2U, OLED_I2C_TIMEOUT_MS);
}

/**
 * @brief  向 SSD1306 发送多字节数据
 * @note   用于批量写入显示数据。采用分段发送避免 HAL I2C 单次长度限制。
 *         每段最多发送 128 字节数据 + 1 控制字节 = 129 字节。
 */
void OLED_WriteDataMulti(const uint8_t *data, uint16_t len)
{
    if ((data == NULL) || (len == 0U))
    {
        return;
    }

    /*
     * 策略：使用静态缓冲区，控制字节 0x40 在前，数据在后。
     * 每段最多 128 字节数据，分段发送。
     */
    static uint8_t tx_buf[129];  /* 1 控制字节 + 最多 128 数据字节 */
    tx_buf[0] = OLED_CTRL_DATA;

    while (len > 0U)
    {
        uint16_t chunk = (len > 128U) ? 128U : len;
        memcpy(&tx_buf[1], data, chunk);

        HAL_I2C_Master_Transmit(&OLED_I2C_HANDLE, OLED_I2C_ADDRESS,
                                tx_buf, (uint16_t)(chunk + 1U), OLED_I2C_TIMEOUT_MS);

        data += chunk;
        len  -= chunk;
    }
}

/**
 * @brief  设置 SSD1306 显示位置
 */
void OLED_SetCursor(uint8_t page, uint8_t column)
{
    OLED_WriteCommand(0xB0 | (page & 0x07));          /* 页地址 0~7 */
    OLED_WriteCommand(0x00 | (column & 0x0F));         /* 列低 4 位 */
    OLED_WriteCommand(0x10 | ((column >> 4) & 0x0F));  /* 列高 4 位 */
}

/* ======================== SSD1306 初始化序列 ======================== */

static void SSD1306_InitSequence(void)
{
    /*
     * SSD1306 标准初始化序列，128x64，I2C 模式。
     * 若使用其他分辨率，修改 0xA8 多路复用比和 0xDA COM 引脚配置。
     */

    OLED_WriteCommand(0xAE);  /* Display OFF */

    OLED_WriteCommand(0xD5);  /* Set Display Clock Divide Ratio / Oscillator Frequency */
    OLED_WriteCommand(0x80);  /* 默认值 */

    OLED_WriteCommand(0xA8);  /* Set Multiplex Ratio */
    OLED_WriteCommand(0x3F);  /* 64 MUX (128x64) */

    OLED_WriteCommand(0xD3);  /* Set Display Offset */
    OLED_WriteCommand(0x00);  /* 0 */

    OLED_WriteCommand(0x40);  /* Set Display Start Line = 0 */

    OLED_WriteCommand(0x8D);  /* Charge Pump Setting */
    OLED_WriteCommand(0x14);  /* Enable Charge Pump (内部 DC/DC) */

    OLED_WriteCommand(0x20);  /* Memory Addressing Mode */
    OLED_WriteCommand(0x00);  /* Horizontal Addressing Mode */

    OLED_WriteCommand(0xA1);  /* Segment Re-map (column 127 = SEG0, 左右镜像) */

    OLED_WriteCommand(0xC8);  /* COM Output Scan Direction (remapped mode, 上下镜像) */

    OLED_WriteCommand(0xDA);  /* COM Pins Hardware Configuration */
    OLED_WriteCommand(0x12);  /* Alternative COM pin config, disable COM Left/Right remap */

    OLED_WriteCommand(0x81);  /* Set Contrast Control */
    OLED_WriteCommand(0xCF);  /* 默认对比度 */

    OLED_WriteCommand(0xD9);  /* Set Pre-charge Period */
    OLED_WriteCommand(0xF1);  /* Phase 1: 1 DCLK, Phase 2: 15 DCLKs */

    OLED_WriteCommand(0xDB);  /* Set VCOMH Deselect Level */
    OLED_WriteCommand(0x40);  /* ~0.77 × VCC */

    OLED_WriteCommand(0xA4);  /* Display All On Resume (output follows RAM) */

    OLED_WriteCommand(0xA6);  /* Normal Display (非反色) */

    OLED_WriteCommand(0x2E);  /* Deactivate Scroll */

    /* 短暂延时等待稳定 */
    HAL_Delay(100);

    OLED_WriteCommand(0xAF);  /* Display ON */
}

/* ======================== 显示缓冲区操作 ======================== */

static void Display_ClearBuffer(void)
{
    memset(g_display_buffer, 0x00, sizeof(g_display_buffer));
}

/**
 * @brief  将显示缓冲区刷新到 SSD1306 (逐页批量发送)
 * @note   每页: 设置光标 → 发送 128 字节数据。
 *         与逐字节发送相比显著提升刷新速度。
 */
static void Display_FlushBuffer(void)
{
    for (uint8_t page = 0U; page < SSD1306_PAGES; page++)
    {
        OLED_SetCursor(page, 0);
        OLED_WriteDataMulti(g_display_buffer[page], SSD1306_COLS);
    }
}

/* ======================== 字符绘制 ======================== */

/**
 * @brief  在缓冲区中指定位置绘制一个 ASCII 字符 (5x7 字体)
 * @param  x     列位置 (0~127)
 * @param  page  页 (0~7), 每页 8 像素高
 * @param  ch    ASCII 字符 (32~126)
 */
static void Display_DrawChar(uint8_t x, uint8_t page, char ch)
{
    if ((page >= SSD1306_PAGES) || (x + 5U >= SSD1306_COLS))
    {
        return;
    }

    if ((ch < 32) || (ch > 126))
    {
        ch = '?';
    }

    uint8_t idx = (uint8_t)(ch - 32);

    /* 将 5 列字模写入缓冲区 */
    for (uint8_t i = 0U; i < 5U; i++)
    {
        g_display_buffer[page][x + i] = font_5x7[idx][i];
    }

    /* 字符间距 1 列 (空白) */
    if (x + 5U < SSD1306_COLS)
    {
        g_display_buffer[page][x + 5U] = 0x00;
    }
}

/**
 * @brief  在缓冲区中绘制字符串
 * @param  x     起始列位置
 * @param  page  页 (0~7)
 * @param  str   C 字符串 (以 '\0' 结尾)
 */
static void Display_DrawString(uint8_t x, uint8_t page, const char *str)
{
    if ((str == NULL) || (page >= SSD1306_PAGES))
    {
        return;
    }

    while (*str != '\0')
    {
        /* 每个字符占 6 列 (5 字模 + 1 间距) */
        if (x + 5U >= SSD1306_COLS)
        {
            break;  /* 超出屏幕，截断 */
        }

        Display_DrawChar(x, page, *str);
        x += 6U;
        str++;
    }
}

/* ======================== 公开接口 ======================== */

HAL_StatusTypeDef Display_Init(void)
{
    /* 初始化 SSD1306 */
    SSD1306_InitSequence();

    /* 清空缓冲区并刷新 */
    Display_ClearBuffer();
    Display_FlushBuffer();

    /* 显示启动画面 */
    Display_ShowMessage("STM32G474 Ready", "FPGA Init...");

    return HAL_OK;
}

void Display_Update(const SystemParams_t *params, SystemState_t state, bool fpga_ok)
{
    char line_buf[22];  /* 128px / 6px ≈ 21 字符 + 1 余量 */

    if (params == NULL)
    {
        return;
    }

    Display_ClearBuffer();

    /*
     * 布局 (8 页 × 128 列):
     *   Page 0: "FREQ: xxxx Hz"
     *   Page 1: "TARGET: x.x Vpp"
     *   Page 2: "INPUT: x.xxx Vpp"
     *   Page 3: "STATE: xxxxxx"
     *   Page 4: "FPGA: OK / FAULT"
     *   Page 5: "ENA: ON / OFF"
     *   Page 6~7: (保留，可显示错误信息)
     */

    /* Line 0: 当前频率 */
    snprintf(line_buf, sizeof(line_buf), "FREQ: %lu Hz", (unsigned long)params->frequency_hz);
    Display_DrawString(0, 0, line_buf);

    /* Line 1: 目标输出电压 */
    snprintf(line_buf, sizeof(line_buf), "TARGET: %.1f Vpp", (double)params->target_output_vpp);
    Display_DrawString(0, 1, line_buf);

    /* Line 2: 计算所得所需输入电压 */
    snprintf(line_buf, sizeof(line_buf), "INPUT: %.3f Vpp", (double)params->required_input_vpp);
    Display_DrawString(0, 2, line_buf);

    /* Line 3: 系统状态 */
    snprintf(line_buf, sizeof(line_buf), "STATE: %s", System_StateToString(state));
    Display_DrawString(0, 3, line_buf);

    /* Line 4: FPGA 通信状态 */
    snprintf(line_buf, sizeof(line_buf), "FPGA: %s", fpga_ok ? "OK" : "FAULT");
    Display_DrawString(0, 4, line_buf);

    /* Line 5: 输出使能状态 */
    snprintf(line_buf, sizeof(line_buf), "ENA: %s", params->output_enabled ? "ON" : "OFF");
    Display_DrawString(0, 5, line_buf);

    /* Line 6~7: 如有错误则显示 */
    AppError_t err = App_GetLastError();
    if (err != APP_OK)
    {
        snprintf(line_buf, sizeof(line_buf), "ERR: %s", App_ErrorToString(err));
        Display_DrawString(0, 6, line_buf);
    }

    Display_FlushBuffer();
}

void Display_ShowMessage(const char *line1, const char *line2)
{
    Display_ClearBuffer();

    /* 居中显示两行消息 */
    if (line1 != NULL)
    {
        uint8_t len = (uint8_t)strlen(line1);
        uint8_t x = (len < 21U) ? (uint8_t)((128U - len * 6U) / 2U) : 0U;
        Display_DrawString(x, 2, line1);
    }

    if (line2 != NULL)
    {
        uint8_t len = (uint8_t)strlen(line2);
        uint8_t x = (len < 21U) ? (uint8_t)((128U - len * 6U) / 2U) : 0U;
        Display_DrawString(x, 4, line2);
    }

    Display_FlushBuffer();
}

void Display_Clear(void)
{
    Display_ClearBuffer();
    Display_FlushBuffer();
}
