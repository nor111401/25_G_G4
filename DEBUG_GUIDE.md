# 调试指南

## 1. 硬件上电检查

| 测什么 | 怎么测 | 预期 |
|--------|--------|------|
| 3.3V ↔ GND 短路 | 万用表电阻档 | >1kΩ |
| HSE 起振 | 示波器 ×10 探头测 PF0 | 8MHz 正弦 |
| FPGA 配置完成 | 测 DONE 脚 | 高电平 |
| SPI 线序 | 通断档 | PA5=SCK, PA7=MOSI, PA6=MISO, PB0=CS |

## 2. STM32 最小化验证

```c
// main.c USER CODE BEGIN 2 最前面插入:
// PB2 接 LED→闪 10 次→确认 MCU 能跑
for (int i = 0; i < 10; i++) {
    HAL_GPIO_TogglePin(GPIOB, GPIO_PIN_2);
    HAL_Delay(200);
}
```

加 printf（SWO 或 UART）打印关键状态：
```c
printf("CLK:%luMHz FPGA:%s\r\n", HAL_RCC_GetHCLKFreq()/1000000,
       (FPGA_Init()==HAL_OK)?"OK":"FAIL");
```

## 3. SPI 通信验证

**示波器四通道同时抓：SCK + MOSI + MISO + CS**

| 检查项 | 错了说明 |
|--------|----------|
| 一帧 = 64 个 SCK 脉冲 | SPI DataSize 不是 8 bit |
| SCK 空闲 = 低 | CPOL 配置错 |
| CS 拉低期间 SCK 才有时钟 | CS 时序正确 |

**STM32 自发自收测试**（拔掉 FPGA，短接 MOSI↔MISO）：
```c
uint8_t tx[8] = {0xA5, 0x01, 0,0,0x86,0x37, 0, 0}, rx[8] = {0};
HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, 0);        // CS=L
HAL_SPI_TransmitReceive(&hspi1, tx, rx, 8, 100);
HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, 1);        // CS=H
// rx 应等于 tx
```

**逻辑分析仪解码一帧**（如果有 Saleae/DSLogic）：
```
MOSI: A5 01 00 00 86 37 00 XX
      帧头 命令 ──FTW=34359── 序号 CRC
```

## 4. FPGA 端 ILA 抓信号

Vivado → IP Catalog → ILA，抓这些信号：
```
clk_125m, spi_cs_n, spi_sck, spi_mosi, spi_miso
rx_buf[0..7], frame_valid, shdw_ftw, work_ftw, update_rise
```

触发条件：`spi_cs_n` 下降沿。

关键检查：
- `rx_buf[0]` = 0xA5，`rx_buf[7]` = CRC8 → `frame_valid` = 1
- STM32 发 `FPGA_ApplyUpdate()` 后 → `update_rise` 有一个脉冲
- `work_ftw` ≠ 0 → DDS 在工作

## 5. 输出验证

```c
System_SetModelOutput(1000, 1.0);  // 示波器测 DAC 输出 → 1000Hz 正弦
```

## 常见问题速查

| 症状 | 大概率原因 |
|------|-----------|
| SPI 无波形 | CubeMX 重新生成把 DataSize 改回 4-bit 了 |
| 帧长不对 | 同上 |
| 串口乱码 | HSE 没起振，HSI 被意外选中 |
| FPGA DONE=0 | 没下载 bit 文件 / 配置模式引脚不对 |
| frame_valid=0 | STM32 和 FPGA CRC8 多项式/初值不一致 |
| 波形频率差很多 | FPGA 晶振实际频率和 DDS_CLOCK_HZ 宏不匹配 |
| 按键不响应 | 上拉电阻没焊 / KEY_PRESSED_LEVEL 写反 |
| OLED 不亮 | I2C 地址不对 / PB6/PB7 没配 AF4 |
