# STM32CubeMX 配置指南 —— 2025 电赛 G 题

本文档列出在 STM32CubeMX 中需要配置的所有外设和引脚。
打开 `25_G_G4.ioc` 后按以下步骤配置。

---

## 1. 时钟配置 (Clock Configuration)

| 项目 | 设置 |
|------|------|
| HSE | Crystal/Ceramic Resonator (8 MHz) |
| LSE | Crystal/Ceramic Resonator (32.768 kHz) |
| PLL Source | HSE |
| PLLM | /2 |
| PLLN | ×85 |
| PLLR | /2 (SYSCLK = 170 MHz) |
| PLLQ | /2 (48 MHz for USB/ADC) |
| PLLP | /2 |
| SYSCLK Source | PLLCLK |
| HCLK | /1 (170 MHz) |
| APB1 | /1 (170 MHz) |
| APB2 | /1 (170 MHz) |

> **电压调节**: System Core → PWR → Power Regulator Voltage Scale = Scale 1 (Boost mode)

---

## 2. SPI1 配置 (FPGA 通信)

| 参数 | 设置 |
|------|------|
| Mode | Full-Duplex Master |
| Data Size | **8 Bits** (当前 .ioc 为 4 Bits，必须修改！) |
| Clock Polarity | Low (CPOL=0) |
| Clock Phase | 1 Edge (CPHA=0) |
| NSS | Software |
| Baud Rate Prescaler | /32 (5.3 Mbps, 安全值) 或 /16 (10.6 Mbps) |
| First Bit | MSB |

**引脚**:
- PA5 = SPI1_SCK
- PA6 = SPI1_MISO
- PA7 = SPI1_MOSI

---

## 3. I2C1 配置 (OLED 显示)

| 参数 | 设置 |
|------|------|
| Mode | I2C |
| Speed Mode | Fast Mode (400 kHz) |
| Timing | CubeMX 自动计算 |

**引脚**:
- PB6 = I2C1_SCL (AF4)
- PB7 = I2C1_SDA (AF4)

---

## 4. GPIO 输入引脚 (按键)

| 引脚 | 标签 | 模式 | 上下拉 |
|------|------|------|--------|
| PA0 | KEY_FREQ_UP | Input | Pull-up |
| PA1 | KEY_FREQ_DOWN | Input | Pull-up |
| PA2 | KEY_VOLT_UP | Input | Pull-up |
| PA3 | KEY_START_STOP | Input | Pull-up |

> 注: 若硬件电路为下拉，则将 Pull-up 改为 Pull-down，并修改 `app_config.h` 中 `KEY_PRESSED_LEVEL` 为 1U。

---

## 5. GPIO 输出引脚 (FPGA 控制 / 继电器)

| 引脚 | 标签 | 模式 | 默认电平 |
|------|------|------|----------|
| PB0 | FPGA_CS_N | Output Push-Pull | High |
| PB1 | FPGA_UPDATE | Output Push-Pull | Low |
| PB2 | RANGE_RELAY | Output Push-Pull | Low |
| PB8 | FPGA_RESET_N | Output Push-Pull | High |
| PB9 | FPGA_READY | Input | No pull |

> 注: 如 PB8/PB9 被 I2C 占用（使用 I2C1 PB8=SCL, PB9=SDA 配置时），
> 可将 FPGA_RESET_N/READY 移到其他引脚或通过 `app_config.h` 宏禁用。

---

## 6. 可选: TIM17 配置 (1ms 系统节拍替代 SysTick)

如果希望使用硬件定时器替代 SysTick 作为按键扫描和显示的时基:

| 参数 | 设置 |
|------|------|
| TIM17 | Internal Clock |
| Prescaler | 170-1 = 169 (1 MHz) |
| Counter Period | 1000-1 = 999 (1 kHz) |
| Auto-reload | Enable |
| NVIC | Enable TIM17 interrupt |

---

## 7. 工程设置

| 参数 | 设置 |
|------|------|
| Toolchain | CMake (或 STM32CubeIDE) |
| 堆大小 | 0x800 (建议增大以支持 snprintf) |
| 栈大小 | 0x800 |

---

## 8. 可选功能开关

在 `app_config.h` 中可配置:

```c
#define FPGA_USE_RESET   1U    /* 0=禁用 FPGA 硬件复位 */
#define FPGA_USE_READY   1U    /* 0=不使用 FPGA READY 信号 */
#define VOLTAGE_WRAP_MODE 0U   /* 0=限幅, 1=回卷 */
```

---

## 9. SPI 4-bit 问题说明

当前 `.ioc` 文件中 `SPI1.DataSize = SPI_DATASIZE_4BIT`。这在 `main.c` 代码中
已被手动修改为 `SPI_DATASIZE_8BIT`。**每次 CubeMX 重新生成代码后，需要重新修改此行。**
建议在 CubeMX 中将 SPI1 Data Size 改为 8 Bits 后保存 .ioc。

---

## 10. 编译检查清单

- [ ] `stm32g4xx_hal_conf.h` 中 `HAL_I2C_MODULE_ENABLED` 已启用
- [ ] `stm32g4xx_hal_conf.h` 中 `HAL_TIM_MODULE_ENABLED` 已启用
- [ ] SPI1 Data Size = 8 Bits
- [ ] 所有应用 GPIO 已在 CubeMX 或手动代码中初始化
- [ ] 系统时钟 = 170 MHz (PLL from HSE)
- [ ] Core/Src/ 下所有 .c 文件已加入编译源列表
- [ ] Core/Inc/ 下所有 .h 文件路径已在编译包含路径中
