/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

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

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
SPI_HandleTypeDef hspi1;

/* USER CODE BEGIN PV */

/* 系统主循环定时变量 */
static uint32_t g_last_display_update = 0U;
static uint32_t g_last_key_scan       = 0U;

/* FPGA 状态轮询 */
static uint32_t g_last_fpga_check     = 0U;
static bool     g_fpga_ok             = false;

/*
 * I2C 句柄 —— 若 CubeMX 已配置 I2C1 并生成了 hi2c1，请删除下行以避免重复定义！
 * CubeMX 生成的 hi2c1 通常位于 main.c 的 Private variables 区域（非 USER CODE）。
 */
I2C_HandleTypeDef hi2c1;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_SPI1_Init(void);
/* USER CODE BEGIN PFP */
static void MX_I2C1_Init(void);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_SPI1_Init();
  MX_I2C1_Init();
  /* USER CODE BEGIN 2 */

  /* ---- 应用层初始化 ---- */

  /* 初始化显示 (I2C 已在 CubeMX 中配置) */
  Display_Init();

  /* 初始化按键扫描状态机 */
  Key_Init();

  /* 初始化系统状态机 (包含 FPGA 检测、通信自检) */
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

  /* 初始化时间戳基准 */
  g_last_display_update = HAL_GetTick();
  g_last_key_scan       = HAL_GetTick();
  g_last_fpga_check     = HAL_GetTick();

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */

    uint32_t now = HAL_GetTick();

    /* ================================================================ */
    /* 1. 按键扫描 (每 1ms 执行一次)                                     */
    /* ================================================================ */
    if ((now - g_last_key_scan) >= 1U)
    {
      g_last_key_scan = now;
      Key_ScanTask();
    }

    /* ================================================================ */
    /* 2. 处理按键事件                                                   */
    /* ================================================================ */
    {
      KeyId_t    key_id;
      KeyEvent_t event = Key_GetEvent(&key_id);

      if (event == KEY_EVENT_SHORT_PRESS || event == KEY_EVENT_LONG_REPEAT)
      {
        SystemState_t state = System_GetState();
        const SystemParams_t *params = System_GetParams();

        switch (key_id)
        {
        case KEY_ID_FREQ_UP:
          if (state == SYSTEM_STATE_READY || state == SYSTEM_STATE_RUNNING
              || state == SYSTEM_STATE_STOPPED)
          {
            uint32_t new_freq = params->frequency_hz + FREQ_STEP_HZ;
            if (new_freq > FREQ_MAX_HZ)
            {
              new_freq = FREQ_MIN_HZ;
            }
            System_SetModelOutput(new_freq, params->target_output_vpp);
          }
          break;

        case KEY_ID_FREQ_DOWN:
          if (state == SYSTEM_STATE_READY || state == SYSTEM_STATE_RUNNING
              || state == SYSTEM_STATE_STOPPED)
          {
            uint32_t new_freq;
            if (params->frequency_hz <= FREQ_MIN_HZ)
            {
              new_freq = FREQ_MAX_HZ;
            }
            else
            {
              new_freq = params->frequency_hz - FREQ_STEP_HZ;
            }
            System_SetModelOutput(new_freq, params->target_output_vpp);
          }
          break;

        case KEY_ID_VOLT_UP:
          if (state == SYSTEM_STATE_READY || state == SYSTEM_STATE_RUNNING
              || state == SYSTEM_STATE_STOPPED)
          {
            float new_vpp = params->target_output_vpp + TARGET_VPP_STEP;

#if (VOLTAGE_WRAP_MODE == 1U)
            if (new_vpp > TARGET_VPP_MAX + FLOAT_EPSILON)
            {
              new_vpp = TARGET_VPP_MIN;
            }
#else
            if (new_vpp > TARGET_VPP_MAX + FLOAT_EPSILON)
            {
              new_vpp = TARGET_VPP_MAX;
            }
#endif
            System_SetModelOutput(params->frequency_hz, new_vpp);
          }
          break;

        case KEY_ID_START_STOP:
          if (state == SYSTEM_STATE_READY)
          {
            /* 首次启动: 计算模型参数并配置 FPGA，然后使能输出 */
            System_SetModelOutput(params->frequency_hz, params->target_output_vpp);
          }
          else if (state == SYSTEM_STATE_STOPPED)
          {
            System_StartOutput();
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
        /* 长按 START_STOP 从 ERROR 状态尝试恢复 */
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

    /* ================================================================ */
    /* 3. 系统状态机任务 (处理继电器稳定等待等非阻塞逻辑)               */
    /* ================================================================ */
    System_Task();

    /* ================================================================ */
    /* 4. FPGA 状态定期检查 (每 500ms)                                   */
    /* ================================================================ */
    if ((now - g_last_fpga_check) >= 500U)
    {
      g_last_fpga_check = now;
      uint8_t fpga_state = 0U;

      if (FPGA_ReadState(&fpga_state) == HAL_OK)
      {
        g_fpga_ok = ((fpga_state & FPGA_STATE_READY) != 0U) &&
                    ((fpga_state & FPGA_STATE_MMCM_LOCKED) != 0U);
      }
      else
      {
        g_fpga_ok = false;
      }

      /* SPI 错误累计达到阈值 → 进入 ERROR 状态 */
      if (FPGA_GetSPIErrorCount() >= MAX_ERROR_COUNT_SPI)
      {
        SystemState_t state = System_GetState();
        if (state != SYSTEM_STATE_ERROR && state != SYSTEM_STATE_INIT)
        {
          App_SetError(APP_ERROR_SPI);
          /* 状态机会在处理 ERROR 时自动关闭输出 */
        }
      }
    }

    /* ================================================================ */
    /* 5. OLED 定期刷新 (每 100ms)                                      */
    /* ================================================================ */
    if ((now - g_last_display_update) >= OLED_REFRESH_MS)
    {
      g_last_display_update = now;
      Display_Update(System_GetParams(), System_GetState(), g_fpga_ok);
    }

  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1_BOOST);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  *
  * HSE = 8 MHz → PLL → SYSCLK = 170 MHz
  *
  * PLL 配置:
  *   PLLM = 2  (f_VCO_in = 8/2 = 4 MHz)
  *   PLLN = 85 (f_VCO = 4×85 = 340 MHz, 在 128~544 MHz 范围内)
  *   PLLR = 2  (SYSCLK = 340/2 = 170 MHz)
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState       = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState   = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource  = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM       = RCC_PLLM_DIV2;
  RCC_OscInitStruct.PLL.PLLN       = 85;
  RCC_OscInitStruct.PLL.PLLP       = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ       = RCC_PLLQ_DIV2;
  RCC_OscInitStruct.PLL.PLLR       = RCC_PLLR_DIV2;

  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
                              | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource   = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider  = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  /* 170 MHz 需要 4 个 Flash 等待周期 (Vcore Range 1 Boost) */
  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief SPI1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_SPI1_Init(void)
{

  /* USER CODE BEGIN SPI1_Init 0 */

  /* USER CODE END SPI1_Init 0 */

  /* USER CODE BEGIN SPI1_Init 1 */

  /* USER CODE END SPI1_Init 1 */
  /* SPI1 parameter configuration*/
  hspi1.Instance = SPI1;
  hspi1.Init.Mode = SPI_MODE_MASTER;
  hspi1.Init.Direction = SPI_DIRECTION_2LINES;
  hspi1.Init.DataSize = SPI_DATASIZE_8BIT;
  hspi1.Init.CLKPolarity = SPI_POLARITY_LOW;
  hspi1.Init.CLKPhase = SPI_PHASE_1EDGE;
  hspi1.Init.NSS = SPI_NSS_SOFT;
  hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_16;
  hspi1.Init.FirstBit = SPI_FIRSTBIT_MSB;
  hspi1.Init.TIMode = SPI_TIMODE_DISABLE;
  hspi1.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
  hspi1.Init.CRCPolynomial = 7;
  hspi1.Init.CRCLength = SPI_CRC_LENGTH_DATASIZE;
  hspi1.Init.NSSPMode = SPI_NSS_PULSE_ENABLE;
  if (HAL_SPI_Init(&hspi1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN SPI1_Init 2 */

  /* USER CODE END SPI1_Init 2 */

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  /* USER CODE BEGIN MX_GPIO_Init_1 */
  /* 使能 GPIOB 时钟（已在 CubeMX 中使能 GPIOA/C/F） */
  __HAL_RCC_GPIOB_CLK_ENABLE();
  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOF_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* ---- 应用层 GPIO 初始化 ---- */
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  /* FPGA 控制信号: CS_N (PB0, 推挽输出, 默认高), UPDATE (PB1, 推挽输出, 默认低) */
  GPIO_InitStruct.Pin   = FPGA_CS_N_PIN | FPGA_UPDATE_PIN;
  GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull  = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /* 设置默认电平 */
  FPGA_CS_HIGH();
  FPGA_UPDATE_LOW();

#if (FPGA_USE_RESET == 1U)
  /* FPGA RESET_N (PB8, 推挽输出, 默认高) */
  GPIO_InitStruct.Pin   = FPGA_RESET_N_PIN;
  GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull  = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);
  FPGA_RESET_HIGH();
#endif

#if (FPGA_USE_READY == 1U)
  /* FPGA READY (PB9, 输入, 无上下拉) */
  GPIO_InitStruct.Pin   = FPGA_READY_PIN;
  GPIO_InitStruct.Mode  = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull  = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);
#endif

  /* 按键 (PA0~PA3, 输入, 上拉) */
  GPIO_InitStruct.Pin   = KEY_FREQ_UP_PIN | KEY_FREQ_DOWN_PIN
                        | KEY_VOLT_UP_PIN | KEY_START_STOP_PIN;
  GPIO_InitStruct.Mode  = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull  = (KEY_PRESSED_LEVEL == 0U) ? GPIO_PULLUP : GPIO_PULLDOWN;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

/**
  * @brief I2C1 Initialization Function (OLED 显示)
  * @note  PB6 = SCL, PB7 = SDA, Fast Mode 400kHz
  *        若 CubeMX 已配置 I2C1，可删除此函数
  */
static void MX_I2C1_Init(void)
{
  hi2c1.Instance             = I2C1;
  /*
   * I2C 时序计算 (PCLK1 = 170 MHz, 目标 400 kHz Fast Mode):
   *   PRESC = 0, SCLDEL = 16, SDADEL = 0, SCLH = 110, SCLL = 250
   *   实际 SCL ≈ 426 kHz (含估算上升沿时间)
   *   建议使用 STM32CubeMX 重新计算精确时序
   */
  hi2c1.Init.Timing          = 0x01006EFA;
  hi2c1.Init.OwnAddress1     = 0;
  hi2c1.Init.AddressingMode  = I2C_ADDRESSINGMODE_7BIT;
  hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c1.Init.OwnAddress2     = 0;
  hi2c1.Init.OwnAddress2Masks = I2C_OA2_NOMASK;
  hi2c1.Init.GeneralCallMode  = I2C_GENERALCALL_DISABLE;
  hi2c1.Init.NoStretchMode    = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c1) != HAL_OK)
  {
    Error_Handler();
  }

  /* 配置模拟滤波器 */
  HAL_I2CEx_ConfigAnalogFilter(&hi2c1, I2C_ANALOGFILTER_ENABLE);

  /* 配置数字滤波器 */
  HAL_I2CEx_ConfigDigitalFilter(&hi2c1, 0);
}

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
