/**
 * @file    main_app_template.c
 * @brief   main.c 应用代码模板 (仅供参考，已集成到 main.c)
 *
 * ╔══════════════════════════════════════════════════════════════╗
 * ║  注意: 本文件中的代码已集成到 main.c 的 USER CODE 区域中!   ║
 * ║  本文件仅作为参考文档保留，不应参与编译。                    ║
 * ║  如需修改应用逻辑，请直接编辑 main.c。                       ║
 * ╚══════════════════════════════════════════════════════════════╝
 *
 * 使用方式 (首次搭建):
 *   1. 在 CubeMX 中按 CubeMX_Config_Guide.md 配置外设
 *   2. 生成代码后检查 main.c 中各 USER CODE 区域是否正确
 *   3. 将 Core/Inc/*.h 和 Core/Src/*.c 加入工程编译
 *
 * 工程文件结构:
 *   Core/Inc/
 *     app_config.h      - 硬件参数与宏定义
 *     app_error.h       - 错误码管理
 *     app_state.h       - 系统状态机
 *     fpga_comm.h       - FPGA SPI 通信
 *     dds_control.h     - DDS 频率控制字
 *     output_range.h    - 输出量程管理
 *     model_control.h   - 传递函数模型计算
 *     key.h             - 非阻塞按键扫描
 *     display.h         - OLED 显示
 *   Core/Src/
 *     main.c            - 主程序 (包含应用集成代码)
 *     ... (各模块 .c 文件)
 *     main_app_template.c - 本文件 (参考文档，不参与编译)
 */

/*
 * ====================================================================
 * 1. Includes —— 在 main.c 顶部 USER CODE BEGIN Includes 区域添加
 * ====================================================================
 */

#if 0  /* --- 复制以下内容到 main.c 的 USER CODE BEGIN Includes --- */

/* 应用模块头文件 */
#include "app_config.h"
#include "app_error.h"
#include "app_state.h"
#include "fpga_comm.h"
#include "dds_control.h"
#include "model_control.h"
#include "output_range.h"
#include "key.h"
#include "display.h"

/* 标准库 */
#include <stdio.h>
#include <string.h>

#endif  /* --- USER CODE END Includes --- */


/*
 * ====================================================================
 * 2. 全局变量 —— 在 USER CODE BEGIN PV 区域添加
 * ====================================================================
 */

#if 0  /* --- 复制以下内容到 main.c 的 USER CODE BEGIN PV --- */

/* 系统主循环定时变量 */
static uint32_t g_last_display_update = 0U;
static uint32_t g_last_key_scan       = 0U;

/* FPGA 状态轮询 */
static uint32_t g_last_fpga_check     = 0U;
static bool     g_fpga_ok             = false;

#endif  /* --- USER CODE END PV --- */


/*
 * ====================================================================
 * 3. 应用初始化 —— 在 USER CODE BEGIN 2 区域添加
 *    位置: 外设初始化完成后, while(1) 之前
 * ====================================================================
 */

#if 0  /* --- 复制以下内容到 main.c 的 USER CODE BEGIN 2 --- */

  /* ---- 应用层初始化 ---- */

  /* 初始化显示 */
  Display_Init();

  /* 初始化按键扫描 */
  Key_Init();

  /* 初始化系统状态机 (包含 FPGA 检测) */
  HAL_StatusTypeDef init_status = System_Init();

  if (init_status == HAL_OK)
  {
    Display_ShowMessage("System Ready", "Press START");
  }
  else
  {
    char err_buf[22];
    snprintf(err_buf, sizeof(err_buf), "Error: %s", App_ErrorToString(App_GetLastError()));
    Display_ShowMessage("INIT FAILED", err_buf);
  }

  /* 初始化时间戳 */
  g_last_display_update = HAL_GetTick();
  g_last_key_scan       = HAL_GetTick();
  g_last_fpga_check     = HAL_GetTick();

#endif  /* --- USER CODE END 2 --- */


/*
 * ====================================================================
 * 4. 主循环 —— 在 while(1) 内的 USER CODE BEGIN 3 区域添加
 * ====================================================================
 */

#if 0  /* --- 复制以下内容到 main.c 的 USER CODE BEGIN 3 --- */

    uint32_t now = HAL_GetTick();

    /* =========================== */
    /* 1ms 按键扫描 (每次循环执行, 因为 HAL_GetTick 精度为 1ms) */
    /* =========================== */
    if ((now - g_last_key_scan) >= 1U)
    {
        g_last_key_scan = now;
        Key_ScanTask();
    }

    /* =========================== */
    /* 处理按键事件 */
    /* =========================== */
    {
        KeyId_t   key_id;
        KeyEvent_t event = Key_GetEvent(&key_id);

        if (event == KEY_EVENT_SHORT_PRESS || event == KEY_EVENT_LONG_REPEAT)
        {
            SystemState_t state = System_GetState();
            const SystemParams_t *params = System_GetParams();

            switch (key_id)
            {
            case KEY_ID_FREQ_UP:
                if (state == SYSTEM_STATE_READY || state == SYSTEM_STATE_RUNNING)
                {
                    uint32_t new_freq = params->frequency_hz + FREQ_STEP_HZ;
                    if (new_freq > FREQ_MAX_HZ)
                    {
                        new_freq = FREQ_MIN_HZ;  /* 循环 */
                    }
                    System_SetModelOutput(new_freq, params->target_output_vpp);
                }
                break;

            case KEY_ID_FREQ_DOWN:
                if (state == SYSTEM_STATE_READY || state == SYSTEM_STATE_RUNNING)
                {
                    uint32_t new_freq;
                    if (params->frequency_hz <= FREQ_MIN_HZ)
                    {
                        new_freq = FREQ_MAX_HZ;  /* 循环 */
                    }
                    else
                    {
                        new_freq = params->frequency_hz - FREQ_STEP_HZ;
                    }
                    System_SetModelOutput(new_freq, params->target_output_vpp);
                }
                break;

            case KEY_ID_VOLT_UP:
                if (state == SYSTEM_STATE_READY || state == SYSTEM_STATE_RUNNING)
                {
                    float new_vpp = params->target_output_vpp + TARGET_VPP_STEP;

#if (VOLTAGE_WRAP_MODE == 1U)
                    /* 回卷模式 */
                    if (new_vpp > TARGET_VPP_MAX + FLOAT_EPSILON)
                    {
                        new_vpp = TARGET_VPP_MIN;
                    }
#else
                    /* 限制模式 */
                    if (new_vpp > TARGET_VPP_MAX + FLOAT_EPSILON)
                    {
                        new_vpp = TARGET_VPP_MAX;
                    }
#endif
                    System_SetModelOutput(params->frequency_hz, new_vpp);
                }
                break;

            case KEY_ID_START_STOP:
                if (state == SYSTEM_STATE_READY || state == SYSTEM_STATE_STOPPED)
                {
                    /* 首次启动: 计算并设置参数 */
                    if (state == SYSTEM_STATE_READY)
                    {
                        System_SetModelOutput(params->frequency_hz,
                                              params->target_output_vpp);
                    }
                    else
                    {
                        System_StartOutput();
                    }
                }
                else if (state == SYSTEM_STATE_RUNNING)
                {
                    System_StopOutput();
                }
                break;

            default:
                break;
            }
        }
        else if (event == KEY_EVENT_LONG_PRESS)
        {
            /* 长按 START_STOP 可从 ERROR 状态尝试恢复 */
            if (key_id == KEY_ID_START_STOP)
            {
                SystemState_t state = System_GetState();
                if (state == SYSTEM_STATE_ERROR)
                {
                    System_RecoverFromError();
                }
            }
        }
    }

    /* =========================== */
    /* 系统状态机任务 (继电器等待等) */
    /* =========================== */
    System_Task();

    /* =========================== */
    /* FPGA 状态定期检查 (可选) */
    /* =========================== */
    if ((now - g_last_fpga_check) >= 500U)  /* 每 500ms 检查一次 */
    {
        g_last_fpga_check = now;
        uint8_t fpga_state = 0U;
        if (FPGA_ReadState(&fpga_state) == HAL_OK)
        {
            g_fpga_ok = ((fpga_state & FPGA_STATE_READY) != 0U) &&
                        ((fpga_state & FPGA_STATE_MMCM_LOCKED) != 0U);

            /* 运行时 FPGA 异常检测 */
            if (!g_fpga_ok)
            {
                SystemParams_t *p = (SystemParams_t *)System_GetParams();
                /* 仅计数, 不直接跳 ERROR, 给恢复机会 */
                /* 注: 这里通过 System_GetParams 只读方式拿不到可写指针,
                   实际使用请通过 System_GetFPGAStatusErrors 接口或内部处理 */
            }
        }
        else
        {
            g_fpga_ok = false;
        }

        /* SPI 错误累计达到阈值 -> ERROR */
        if (FPGA_GetSPIErrorCount() >= MAX_ERROR_COUNT_SPI)
        {
            SystemState_t state = System_GetState();
            if (state != SYSTEM_STATE_ERROR)
            {
                /* 进入 ERROR 状态, 输出已由状态机自动关闭 */
                App_SetError(APP_ERROR_SPI);
                /* 状态机在 System_Task 中处理转换 */
            }
        }
    }

    /* =========================== */
    /* OLED 刷新 (非阻塞, 定期刷新) */
    /* =========================== */
    if ((now - g_last_display_update) >= OLED_REFRESH_MS)
    {
        g_last_display_update = now;
        Display_Update(System_GetParams(), System_GetState(), g_fpga_ok);
    }

#endif  /* --- USER CODE END 3 --- */


/*
 * ====================================================================
 * 5. SysTick 或定时器回调 —— 可选, 如果不在主循环中做按键扫描
 *    位置: stm32g4xx_it.c 的 SysTick_Handler 中
 *    ⚠️ 中断中不能做浮点/OLED刷新, 仅做按键扫描状态更新
 * ====================================================================
 */

#if 0  /* --- 复制到 stm32g4xx_it.c 的 USER CODE BEGIN SysTick_IRQn 0 --- */
  /*
   * 如果主循环因为其他原因无法保证 1ms 调用 Key_ScanTask,
   * 可将 Key_ScanTask() 放在此处。
   * 但注意: 不在中断中做浮点或 OLED。
   */
  /* Key_ScanTask(); */
#endif  /* --- USER CODE END SysTick_IRQn 0 --- */
