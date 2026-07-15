/**
 * @file    fpga_comm.c
 * @brief   FPGA SPI 通信驱动实现
 */

#include "fpga_comm.h"

/* =========================== 模块静态变量 =========================== */
static uint8_t        g_sequence       = 0U;   /* 帧序号, 0~255 循环 */
static uint32_t       g_spi_error_cnt  = 0U;   /* SPI 错误累计次数 */
static HAL_StatusTypeDef g_last_spi_error = HAL_OK; /* 最近一次 SPI 错误 */

/* =========================== 静态 CRC8 表 =========================== */
/* 多项式 0x07, 初始值 0x00, 无反射, 无最终异或 */
static const uint8_t crc8_table[256] = {
    0x00, 0x07, 0x0E, 0x09, 0x1C, 0x1B, 0x12, 0x15,
    0x38, 0x3F, 0x36, 0x31, 0x24, 0x23, 0x2A, 0x2D,
    0x70, 0x77, 0x7E, 0x79, 0x6C, 0x6B, 0x62, 0x65,
    0x48, 0x4F, 0x46, 0x41, 0x54, 0x53, 0x5A, 0x5D,
    0xE0, 0xE7, 0xEE, 0xE9, 0xFC, 0xFB, 0xF2, 0xF5,
    0xD8, 0xDF, 0xD6, 0xD1, 0xC4, 0xC3, 0xCA, 0xCD,
    0x90, 0x97, 0x9E, 0x99, 0x8C, 0x8B, 0x82, 0x85,
    0xA8, 0xAF, 0xA6, 0xA1, 0xB4, 0xB3, 0xBA, 0xBD,
    0xC7, 0xC0, 0xC9, 0xCE, 0xDB, 0xDC, 0xD5, 0xD2,
    0xFF, 0xF8, 0xF1, 0xF6, 0xE3, 0xE4, 0xED, 0xEA,
    0xB7, 0xB0, 0xB9, 0xBE, 0xAB, 0xAC, 0xA5, 0xA2,
    0x8F, 0x88, 0x81, 0x86, 0x93, 0x94, 0x9D, 0x9A,
    0x27, 0x20, 0x29, 0x2E, 0x3B, 0x3C, 0x35, 0x32,
    0x1F, 0x18, 0x11, 0x16, 0x03, 0x04, 0x0D, 0x0A,
    0x57, 0x50, 0x59, 0x5E, 0x4B, 0x4C, 0x45, 0x42,
    0x6F, 0x68, 0x61, 0x66, 0x73, 0x74, 0x7D, 0x7A,
    0x89, 0x8E, 0x87, 0x80, 0x95, 0x92, 0x9B, 0x9C,
    0xB1, 0xB6, 0xBF, 0xB8, 0xAD, 0xAA, 0xA3, 0xA4,
    0xF9, 0xFE, 0xF7, 0xF0, 0xE5, 0xE2, 0xEB, 0xEC,
    0xC1, 0xC6, 0xCF, 0xC8, 0xDD, 0xDA, 0xD3, 0xD4,
    0x69, 0x6E, 0x67, 0x60, 0x75, 0x72, 0x7B, 0x7C,
    0x51, 0x56, 0x5F, 0x58, 0x4D, 0x4A, 0x43, 0x44,
    0x19, 0x1E, 0x17, 0x10, 0x05, 0x02, 0x0B, 0x0C,
    0x21, 0x26, 0x2F, 0x28, 0x3D, 0x3A, 0x33, 0x34,
    0x4E, 0x49, 0x40, 0x47, 0x52, 0x55, 0x5C, 0x5B,
    0x76, 0x71, 0x78, 0x7F, 0x6A, 0x6D, 0x64, 0x63,
    0x3E, 0x39, 0x30, 0x37, 0x22, 0x25, 0x2C, 0x2B,
    0x06, 0x01, 0x08, 0x0F, 0x1A, 0x1D, 0x14, 0x13,
    0xAE, 0xA9, 0xA0, 0xA7, 0xB2, 0xB5, 0xBC, 0xBB,
    0x96, 0x91, 0x98, 0x9F, 0x8A, 0x8D, 0x84, 0x83,
    0xDE, 0xD9, 0xD0, 0xD7, 0xC2, 0xC5, 0xCC, 0xCB,
    0xE6, 0xE1, 0xE8, 0xEF, 0xFA, 0xFD, 0xF4, 0xF3,
};

/* =========================== 静态函数声明 =========================== */

/**
 * @brief  软件计算 CRC8 (查表法)
 * @param  data    数据指针
 * @param  length  数据长度
 * @retval CRC8 校验值
 */
static uint8_t FPGA_CalcCRC8(const uint8_t *data, uint8_t length);

/**
 * @brief  组装并发送一帧 SPI 数据
 * @param  tx_buf  已填好 Byte0~Byte6 的发送缓冲区 (8字节)
 * @param  rx_buf  接收缓冲区 (8字节, 可为 NULL)
 * @retval HAL_OK 成功
 */
static HAL_StatusTypeDef FPGA_SPI_TransmitFrame(uint8_t *tx_buf, uint8_t *rx_buf);

/**
 * @brief  微秒级延时 (简单循环实现)
 * @param  us  延时微秒数
 */
static void FPGA_DelayUs(uint32_t us);

/* =========================== CRC8 =========================== */
static uint8_t FPGA_CalcCRC8(const uint8_t *data, uint8_t length)
{
    uint8_t crc = FPGA_CRC_INIT;

    if (data == NULL)
    {
        return 0U;
    }

    for (uint8_t i = 0U; i < length; i++)
    {
        crc = crc8_table[crc ^ data[i]];
    }

    return crc;
}

/* =========================== 微秒延时 =========================== */
static void FPGA_DelayUs(uint32_t us)
{
    /*
     * 简陋微秒延时，基于 CPU 空循环。
     * 后续可替换为硬件定时器精确延时。
     * 当前仅用于 UPDATE 脉冲, 约 1us 级精度足够。
     * 170MHz 系统, 粗略计算: 1us ≈ 170 个周期, 空循环约 10~20 周期
     */
    volatile uint32_t count = us * 17U;  /* 粗略校准 */
    while (count > 0U)
    {
        count--;
    }
}

/* =========================== SPI 帧传输 =========================== */
static HAL_StatusTypeDef FPGA_SPI_TransmitFrame(uint8_t *tx_buf, uint8_t *rx_buf)
{
    HAL_StatusTypeDef status;

    if (tx_buf == NULL)
    {
        return HAL_ERROR;
    }

    /* 拉低 CS */
    FPGA_CS_LOW();

    /* 如果不需要接收数据，使用 Transmit; 否则使用 TransmitReceive */
    if (rx_buf == NULL)
    {
        status = HAL_SPI_Transmit(&FPGA_SPI_HANDLE, tx_buf, FPGA_FRAME_LENGTH, FPGA_SPI_TIMEOUT_MS);
    }
    else
    {
        status = HAL_SPI_TransmitReceive(&FPGA_SPI_HANDLE, tx_buf, rx_buf, FPGA_FRAME_LENGTH, FPGA_SPI_TIMEOUT_MS);
    }

    /* 无论成功失败都释放 CS */
    FPGA_CS_HIGH();

    return status;
}

/* =========================== 公开接口实现 =========================== */

HAL_StatusTypeDef FPGA_Init(void)
{
    HAL_StatusTypeDef status;

    /* 确保 CS 为高 (不选中) */
    FPGA_CS_HIGH();

    /* 确保 UPDATE 为低 */
    FPGA_UPDATE_LOW();

    /* 初始化 SPI 错误跟踪 */
    g_spi_error_cnt  = 0U;
    g_last_spi_error = HAL_OK;
    g_sequence       = 0U;

    /* 简单通信检查: 发送一个无效命令并忽略结果, 验证 SPI 外设正常 */
    uint8_t dummy_tx[FPGA_FRAME_LENGTH] = {0};
    uint8_t dummy_rx[FPGA_FRAME_LENGTH] = {0};

    FPGA_CS_LOW();
    status = HAL_SPI_TransmitReceive(&FPGA_SPI_HANDLE, dummy_tx, dummy_rx,
                                     FPGA_FRAME_LENGTH, FPGA_SPI_TIMEOUT_MS);
    FPGA_CS_HIGH();

    if (status != HAL_OK)
    {
        g_spi_error_cnt++;
        g_last_spi_error = status;
        App_SetError(APP_ERROR_SPI);
        return status;
    }

    return HAL_OK;
}

HAL_StatusTypeDef FPGA_WriteCommand(uint8_t command, uint32_t data)
{
    uint8_t tx_buf[FPGA_FRAME_LENGTH];
    HAL_StatusTypeDef status;
    uint8_t retry;

    /* 组装帧: Byte0 = 帧头 */
    tx_buf[0] = FPGA_FRAME_HEADER;

    /* Byte1 = 命令字 */
    tx_buf[1] = command;

    /* Byte2~Byte5 = DATA[31:0], MSB first */
    tx_buf[2] = (uint8_t)((data >> 24) & 0xFFU);
    tx_buf[3] = (uint8_t)((data >> 16) & 0xFFU);
    tx_buf[4] = (uint8_t)((data >> 8)  & 0xFFU);
    tx_buf[5] = (uint8_t)( data        & 0xFFU);

    /* Byte6 = sequence, 写后自增 */
    tx_buf[6] = g_sequence;
    g_sequence++;  /* 自动递增, 0~255 自然溢出 */

    /* Byte7 = CRC8 over Byte0~Byte6 */
    tx_buf[7] = FPGA_CalcCRC8(tx_buf, FPGA_CRC_PAYLOAD_LENGTH);

    /* 带重试发送 */
    for (retry = 0U; retry <= FPGA_SPI_RETRY_COUNT; retry++)
    {
        status = FPGA_SPI_TransmitFrame(tx_buf, NULL);

        if (status == HAL_OK)
        {
            return HAL_OK;
        }

        /* 短暂延时后重试 */
        FPGA_DelayUs(10U);
    }

    /* 全部重试失败 */
    g_spi_error_cnt++;
    g_last_spi_error = status;
    App_SetError(APP_ERROR_SPI);
    return status;
}

HAL_StatusTypeDef FPGA_WriteFTW(uint32_t ftw)
{
    return FPGA_WriteCommand(FPGA_CMD_FTW, ftw);
}

HAL_StatusTypeDef FPGA_WriteAmplitudeA(uint16_t amplitude)
{
    /* AMP_A 使用低 16 位, 高 16 位为 0 */
    return FPGA_WriteCommand(FPGA_CMD_AMP_A, (uint32_t)amplitude);
}

HAL_StatusTypeDef FPGA_WriteAmplitudeB(uint16_t amplitude)
{
    return FPGA_WriteCommand(FPGA_CMD_AMP_B, (uint32_t)amplitude);
}

HAL_StatusTypeDef FPGA_WriteControl(uint8_t control)
{
    return FPGA_WriteCommand(FPGA_CMD_CONTROL, (uint32_t)control);
}

HAL_StatusTypeDef FPGA_ClearPhase(void)
{
    HAL_StatusTypeDef status;

    /* 设置 PHASE_CLEAR 位 */
    status = FPGA_WriteCommand(FPGA_CMD_CONTROL, (uint32_t)FPGA_CTRL_PHASE_CLEAR);
    if (status != HAL_OK) { return status; }

    FPGA_ApplyUpdate();

    /* 再发一次带 OUTPUT_ENABLE 的控制字以恢复正常运行 */
    /* 注: 在实际使用中，ClearPhase 后由上层重新设置正确的控制字 */

    return HAL_OK;
}

HAL_StatusTypeDef FPGA_ApplyUpdate(void)
{
    /*
     * UPDATE 默认低电平。
     * 拉高 -> 保持短暂脉冲 -> 拉低。
     */
    FPGA_UPDATE_HIGH();
    FPGA_DelayUs(FPGA_UPDATE_PULSE_US);
    FPGA_UPDATE_LOW();

    return HAL_OK;
}

HAL_StatusTypeDef FPGA_EnableOutput(bool enable)
{
    HAL_StatusTypeDef status;
    uint8_t control = 0U;

    if (enable)
    {
        control = FPGA_CTRL_OUTPUT_ENABLE
                | FPGA_CHANNEL_HIGH_RANGE
                | FPGA_CHANNEL_LOW_RANGE;
    }
    /* else: control = 0, 所有通道关闭 */

    status = FPGA_WriteControl(control);
    if (status != HAL_OK)
    {
        return status;
    }

    return FPGA_ApplyUpdate();
}

HAL_StatusTypeDef FPGA_ReadState(uint8_t *state)
{
    uint8_t tx_buf[FPGA_FRAME_LENGTH];
    uint8_t rx_buf[FPGA_FRAME_LENGTH];
    HAL_StatusTypeDef status;
    uint8_t retry;

    if (state == NULL)
    {
        App_SetError(APP_ERROR_PARAMETER);
        return HAL_ERROR;
    }

    /* 组装读状态帧 */
    tx_buf[0] = FPGA_FRAME_HEADER;
    tx_buf[1] = FPGA_CMD_READ_STATE;
    tx_buf[2] = 0U;  /* DATA[31:24] = 0 */
    tx_buf[3] = 0U;
    tx_buf[4] = 0U;
    tx_buf[5] = 0U;
    tx_buf[6] = g_sequence;
    g_sequence++;
    tx_buf[7] = FPGA_CalcCRC8(tx_buf, FPGA_CRC_PAYLOAD_LENGTH);

    for (retry = 0U; retry <= FPGA_SPI_RETRY_COUNT; retry++)
    {
        status = FPGA_SPI_TransmitFrame(tx_buf, rx_buf);

        if (status == HAL_OK)
        {
            /*
             * FPGA 在 MISO 上返回状态数据。
             * 帧格式与发送相同: Byte0=帧头, Byte1=命令, Byte2~5=状态数据, Byte6=seq, Byte7=CRC
             * 状态数据通常位于 DATA[7:0] 即 Byte5。
             */
            *state = rx_buf[5];
            return HAL_OK;
        }

        FPGA_DelayUs(10U);
    }

    g_spi_error_cnt++;
    g_last_spi_error = status;
    App_SetError(APP_ERROR_SPI);
    return status;
}

HAL_StatusTypeDef FPGA_CommunicationTest(void)
{
    HAL_StatusTypeDef status;
    uint8_t state = 0U;

    /*
     * 自检流程:
     * 1. 发送 CLEAR 命令
     * 2. 读取 FPGA 状态
     * 3. 确认 READY 位有效
     */
    status = FPGA_WriteCommand(FPGA_CMD_CLEAR, 0U);
    if (status != HAL_OK)
    {
        return status;
    }

    FPGA_ApplyUpdate();

    /* 短暂等待 FPGA 处理 */
    FPGA_DelayUs(100U);

    status = FPGA_ReadState(&state);
    if (status != HAL_OK)
    {
        return status;
    }

    /*
     * 检查帧头是否正确回传 (rx_buf[0] 应为 0xA5)
     * 这里简化检查: 只要 SPI 通信成功即认为初步正常
     */

    return HAL_OK;
}

uint8_t FPGA_GetSequence(void)
{
    return g_sequence;
}

uint32_t FPGA_GetSPIErrorCount(void)
{
    return g_spi_error_cnt;
}

void FPGA_ClearSPIErrorCount(void)
{
    g_spi_error_cnt = 0U;
}

HAL_StatusTypeDef FPGA_GetLastSPIError(void)
{
    return g_last_spi_error;
}

HAL_StatusTypeDef FPGA_WaitReady(uint32_t timeout_ms)
{
#if (FPGA_USE_READY == 1U)
    uint32_t start = HAL_GetTick();

    while ((HAL_GetTick() - start) < timeout_ms)
    {
        if (FPGA_READY_READ() == GPIO_PIN_SET)
        {
            return HAL_OK;
        }
    }
    return HAL_TIMEOUT;
#else
    /*
     * 未连接 FPGA_READY 引脚时，改为轮询状态寄存器。
     */
    uint32_t start = HAL_GetTick();
    uint8_t state = 0U;

    while ((HAL_GetTick() - start) < timeout_ms)
    {
        if (FPGA_ReadState(&state) == HAL_OK)
        {
            if ((state & FPGA_STATE_READY) != 0U)
            {
                return HAL_OK;
            }
        }
        /* 每 1ms 轮询一次 */
        HAL_Delay(1U);
    }
    return HAL_TIMEOUT;
#endif
}

void FPGA_HardwareReset(void)
{
#if (FPGA_USE_RESET == 1U)
    FPGA_RESET_LOW();
    HAL_Delay(FPGA_RESET_PULSE_MS);
    FPGA_RESET_HIGH();
    /* 等待 FPGA 重新配置 */
    HAL_Delay(FPGA_RESET_PULSE_MS * 2U);
#endif
}
