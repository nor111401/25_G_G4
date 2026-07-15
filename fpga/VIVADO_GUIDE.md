# Vivado 项目搭建指南

## 1. 创建工程

```
Vivado → Create Project → Next
  Project name: fpga_dds
  Project location: (任意路径)
  ✓ Create project subdirectory

Project Type: RTL Project
  ✓ Do not specify sources at this time

Default Part:
  Family: Artix-7 (或 Spartan-7 / Kintex-7，根据实际 FPGA 型号)
  Package: (根据实际封装)
  Speed: (根据实际速度等级)
```

## 2. 添加源文件

```
Add Sources → Add or create design sources → Add Files:

  所有文件来自本 fpga/ 目录:
    ☑ fpga_top.v          (顶层)
    ☑ simple_sin_lut.v    (正弦查找表)
    ☑ crc8_calc.v         (CRC8 计算模块，可选)

  ✓ Copy sources into project
```

## 3. 添加约束文件

```
Add Sources → Add or create constraints → Add Files:
    ☑ fpga_pins.xdc       (引脚约束)
```

## 4. 正弦查找表生成

### 方式 A: Vivado Block Memory Generator (推荐)

```
1. 运行 Python 脚本生成 .coe 文件:
   cd fpga/tools
   python gen_sin_lut.py

2. Vivado → IP Catalog → Block Memory Generator
   - Interface Type: Native
   - Memory Type: Single Port ROM
   - Port A Width: 14
   - Port A Depth: 4096
   - ✓ Load Init File: sin_quarter_4096x14.coe
   - Port A Output Registers: 1 (Primitives Output Register)

3. 在 fpga_top.v 中实例化生成的 IP 替换 simple_sin_lut:
   blk_mem_gen_0 u_lut_a (
       .clka  (clk_125m),
       .addra (lut_in_a),
       .douta (sin_val_a)
   );
```

### 方式 B: 使用 $readmemh (小批量调试用)

在 `simple_sin_lut.v` 中取消注释 `$readmemh` 行，并确保 .hex 文件在仿真/综合路径中。

## 5. 综合、实现、生成比特流

```
Flow Navigator:
  Run Synthesis  → 检查警告，确保无错误
  Run Implementation → 检查时序报告
  Generate Bitstream → 下载到 FPGA
```

## 6. 硬件管理器下载

```
Open Hardware Manager → Open Target → Auto Connect
  → Program Device → 选择 .bit 文件 → Program
```

## 7. 上电后验证

- 检查 MMCM 是否锁定 (FPGA 状态寄存器 bit 1)
- STM32 端调用 `FPGA_CommunicationTest()` 验证 SPI 链路
- 连接示波器观察 DAC 输出通道

## 注意事项

1. **时钟**: 确保 FPGA 开发板上有 125MHz (或兼容频率) 的晶振连接到 clk_125m 引脚
2. **MMCM**: 如果实际晶振频率不是 125MHz，在 fpga_top.v 中调整 `DDS_CLK_HZ` 参数
3. **DAC 接口**: dac_out_a/b 为 16-bit 并行输出，根据实际 DAC 芯片时序调整
4. **SPI 引脚**: 确保 .xdc 约束文件中的引脚编号与 STM32 硬件连接一致
5. **I/O 电平**: STM32G474 为 3.3V，确保 FPGA I/O Bank 电压匹配 (VCCO = 3.3V)
