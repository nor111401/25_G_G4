/**
 * @file    app_state.c
 * @brief   系统状态机实现 (单通道简化版)
 */

#include "app_state.h"
#include "fpga_comm.h"
#include "dds_control.h"
#include "model_control.h"
#include "output_range.h"

/* ======================== 模块静态变量 ======================== */
static SystemState_t       g_system_state = SYSTEM_STATE_INIT;
static SystemParams_t      g_params;
static OutputCalibration_t g_calibration;

/* ======================== 状态字符串表 ======================== */
static const char *const state_strings[] = {
    [SYSTEM_STATE_INIT]        = "INIT",
    [SYSTEM_STATE_FPGA_CHECK]  = "FPGA CHECK",
    [SYSTEM_STATE_READY]       = "READY",
    [SYSTEM_STATE_CONFIGURING] = "CONFIGURING",
    [SYSTEM_STATE_RUNNING]     = "RUNNING",
    [SYSTEM_STATE_STOPPED]     = "STOPPED",
    [SYSTEM_STATE_ERROR]       = "ERROR",
};

/* ======================== 静态函数声明 ======================== */
static void System_EnterState(SystemState_t new_state);
static HAL_StatusTypeDef System_ConfigureFPGA(uint32_t ftw, uint16_t amp,
                                              uint8_t control, bool enable_output);

/* ======================== 初始化 ======================== */

HAL_StatusTypeDef System_Init(void)
{
    HAL_StatusTypeDef status;
    uint8_t fpga_state = 0U;

    System_EnterState(SYSTEM_STATE_INIT);

    /* 校准参数 */
    g_calibration.full_scale_vpp = CAL_DEFAULT_FULL_SCALE_VPP;

    /* 运行参数默认值 */
    g_params.frequency_hz       = DEFAULT_FREQUENCY_HZ;
    g_params.target_output_vpp  = DEFAULT_TARGET_VPP;
    g_params.required_input_vpp = 0.0f;
    g_params.amplitude_word     = 0U;
    g_params.ftw                = 0U;
    g_params.output_enabled     = false;
    g_params.fpga_status_errors = 0U;

    /* 初始化 FPGA 通信 */
    status = FPGA_Init();
    if (status != HAL_OK)
    {
        System_EnterState(SYSTEM_STATE_ERROR);
        return status;
    }

    /* FPGA 硬件复位 */
    System_EnterState(SYSTEM_STATE_FPGA_CHECK);
    FPGA_HardwareReset();

    /* 等待 FPGA 就绪 */
    status = FPGA_WaitReady(500U);
    if (status != HAL_OK)
    {
        App_SetError(APP_ERROR_FPGA_NOT_READY);
        System_EnterState(SYSTEM_STATE_ERROR);
        return status;
    }

    /* 读取并验证 FPGA 状态 */
    status = FPGA_ReadState(&fpga_state);
    if (status != HAL_OK)
    {
        System_EnterState(SYSTEM_STATE_ERROR);
        return status;
    }

    if ((fpga_state & FPGA_STATE_MMCM_LOCKED) == 0U)
    {
        App_SetError(APP_ERROR_FPGA_MMCM_UNLOCKED);
        g_params.fpga_status_errors++;
        System_EnterState(SYSTEM_STATE_ERROR);
        return HAL_ERROR;
    }

    /* 通信自检 */
    status = FPGA_CommunicationTest();
    if (status != HAL_OK)
    {
        App_SetError(APP_ERROR_SPI);
        System_EnterState(SYSTEM_STATE_ERROR);
        return status;
    }

    App_ClearError();
    FPGA_ClearSPIErrorCount();
    g_params.fpga_status_errors = 0U;

    System_EnterState(SYSTEM_STATE_READY);
    return HAL_OK;
}

/* ======================== 状态机主任务 ======================== */

void System_Task(void)
{
    /* 单通道版本无异步等待需求，状态机主要用于错误处理 */
    SystemState_t state = System_GetState();

    /* SPI 错误检测 */
    if (FPGA_GetSPIErrorCount() >= MAX_ERROR_COUNT_SPI)
    {
        if (state != SYSTEM_STATE_ERROR && state != SYSTEM_STATE_INIT)
        {
            App_SetError(APP_ERROR_SPI);
            System_EnterState(SYSTEM_STATE_ERROR);
        }
    }
}

/* ======================== 配置 FPGA (单通道) ======================== */

static HAL_StatusTypeDef System_ConfigureFPGA(uint32_t ftw, uint16_t amp,
                                              uint8_t control, bool enable_output)
{
    HAL_StatusTypeDef status;

    System_EnterState(SYSTEM_STATE_CONFIGURING);

    /* 1. 先关闭输出 */
    status = FPGA_EnableOutput(false);
    if (status != HAL_OK) return status;

    /* 2. 发送频率控制字 */
    status = FPGA_WriteFTW(ftw);
    if (status != HAL_OK) return status;

    /* 3. 发送通道 A 幅度 (单通道只使用 A) */
    status = FPGA_WriteAmplitudeA(amp);
    if (status != HAL_OK) return status;

    /* 4. 通道 B 置零 */
    status = FPGA_WriteAmplitudeB(0U);
    if (status != HAL_OK) return status;

    /* 5. 发送控制寄存器 (不含输出使能) */
    status = FPGA_WriteControl(control);
    if (status != HAL_OK) return status;

    /* 6. UPDATE 使配置参数生效 */
    FPGA_ApplyUpdate();

    /* 7. 使能输出 (如果需要) */
    if (enable_output)
    {
        status = FPGA_EnableOutput(true);
        if (status != HAL_OK) return status;
        g_params.output_enabled = true;
        System_EnterState(SYSTEM_STATE_RUNNING);
    }
    else
    {
        g_params.output_enabled = false;
        System_EnterState(SYSTEM_STATE_STOPPED);
    }

    return HAL_OK;
}

/* ======================== 高层接口: 设置模型输出 ======================== */

HAL_StatusTypeDef System_SetModelOutput(uint32_t frequency_hz, float target_output_vpp)
{
    HAL_StatusTypeDef status;
    float required_input_vpp;
    uint16_t amplitude_word;
    uint32_t ftw;

    /* 检查频率和目标电压 */
    if (!Model_IsFrequencyValid(frequency_hz))
    {
        App_SetError(APP_ERROR_PARAMETER);
        return HAL_ERROR;
    }

    if (!Model_IsTargetVppValid(target_output_vpp))
    {
        App_SetError(APP_ERROR_PARAMETER);
        return HAL_ERROR;
    }

    /* 根据模型计算所需输入 Vpp */
    status = Model_CalculateRequiredInput(frequency_hz, target_output_vpp,
                                          &required_input_vpp);
    if (status != HAL_OK) return status;

    /* 计算幅度控制字 (单通道) */
    status = Output_CalculateAmplitude(required_input_vpp, &g_calibration,
                                       &amplitude_word);
    if (status != HAL_OK) return status;

    /* 计算 DDS 频率控制字 */
    status = DDS_CalculateFTW(frequency_hz, &ftw);
    if (status != HAL_OK) return status;

    /* 控制字: 单通道仅使能通道 A */
    uint8_t control = FPGA_CTRL_CHANNEL_A_EN;

    /* 配置 FPGA 并使能输出 */
    status = System_ConfigureFPGA(ftw, amplitude_word, control, true);
    if (status != HAL_OK) return status;

    /* 更新系统参数 */
    g_params.frequency_hz       = frequency_hz;
    g_params.target_output_vpp  = target_output_vpp;
    g_params.required_input_vpp = required_input_vpp;
    g_params.amplitude_word     = amplitude_word;
    g_params.ftw                = ftw;

    return HAL_OK;
}

/* ======================== 启动/停止输出 ======================== */

HAL_StatusTypeDef System_StartOutput(void)
{
    SystemState_t state = System_GetState();
    if (state != SYSTEM_STATE_READY && state != SYSTEM_STATE_STOPPED)
        return HAL_ERROR;

    HAL_StatusTypeDef status = FPGA_EnableOutput(true);
    if (status != HAL_OK) return status;

    g_params.output_enabled = true;
    System_EnterState(SYSTEM_STATE_RUNNING);
    return HAL_OK;
}

HAL_StatusTypeDef System_StopOutput(void)
{
    FPGA_EnableOutput(false);
    g_params.output_enabled = false;
    System_EnterState(SYSTEM_STATE_STOPPED);
    return HAL_OK;
}

/* ======================== 错误恢复 ======================== */

HAL_StatusTypeDef System_RecoverFromError(void)
{
    FPGA_EnableOutput(false);
    g_params.output_enabled = false;

    App_ClearError();
    FPGA_ClearSPIErrorCount();
    g_params.fpga_status_errors = 0U;

    HAL_StatusTypeDef status = FPGA_Init();
    if (status != HAL_OK) { System_EnterState(SYSTEM_STATE_ERROR); return status; }

    FPGA_HardwareReset();

    uint8_t fpga_state = 0U;
    status = FPGA_WaitReady(500U);
    if (status != HAL_OK) { System_EnterState(SYSTEM_STATE_ERROR); return status; }

    status = FPGA_ReadState(&fpga_state);
    if (status == HAL_OK && (fpga_state & FPGA_STATE_MMCM_LOCKED))
    {
        System_EnterState(SYSTEM_STATE_READY);
        return HAL_OK;
    }

    System_EnterState(SYSTEM_STATE_ERROR);
    return HAL_ERROR;
}

/* ======================== 状态管理 ======================== */

static void System_EnterState(SystemState_t new_state)
{
    g_system_state = new_state;

    if (new_state == SYSTEM_STATE_ERROR)
    {
        FPGA_EnableOutput(false);
        g_params.output_enabled = false;
    }
}

SystemState_t System_GetState(void)           { return g_system_state; }

const char *System_StateToString(SystemState_t state)
{
    return (state <= SYSTEM_STATE_ERROR) ? state_strings[state] : "UNKNOWN";
}

const SystemParams_t *System_GetParams(void)  { return &g_params; }
OutputCalibration_t *System_GetCalibration(void) { return &g_calibration; }
uint32_t System_GetFPGAStatusErrors(void)      { return g_params.fpga_status_errors; }
