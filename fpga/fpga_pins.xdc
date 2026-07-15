# ============================================================================
# Vivado 引脚约束文件 —— 2025 电赛 G 题 FPGA DDS
# ============================================================================
# 用户必须根据实际 FPGA 型号和 PCB 布线修改以下引脚号！
# 以下为示例引脚 (基于自定义 PCB 或开发板)，仅供参考。
# ============================================================================

# ---------- 系统时钟 & 复位 ----------
# 125MHz 外部晶振 (连接到 FPGA 的 MRCC/SRCC 引脚以使用内部 PLL)
set_property PACKAGE_PIN R4  [get_ports clk_125m]
set_property IOSTANDARD LVCMOS33 [get_ports clk_125m]
create_clock -period 8.000 -name sys_clk [get_ports clk_125m]

# 复位 (低有效，建议接上拉电阻到 3.3V)
set_property PACKAGE_PIN T3  [get_ports rst_n]
set_property IOSTANDARD LVCMOS33 [get_ports rst_n]

# ---------- SPI 接口 (连接到 STM32) ----------
# PA5 = SCK, PA7 = MOSI, PA6 = MISO, PB0 = CS_N
set_property PACKAGE_PIN A3  [get_ports spi_sck]
set_property IOSTANDARD LVCMOS33 [get_ports spi_sck]

set_property PACKAGE_PIN A4  [get_ports spi_mosi]
set_property IOSTANDARD LVCMOS33 [get_ports spi_mosi]

set_property PACKAGE_PIN A5  [get_ports spi_miso]
set_property IOSTANDARD LVCMOS33 [get_ports spi_miso]

set_property PACKAGE_PIN B3  [get_ports spi_cs_n]
set_property IOSTANDARD LVCMOS33 [get_ports spi_cs_n]

# ---------- 控制信号 ----------
# PB1 = UPDATE
set_property PACKAGE_PIN B4  [get_ports update]
set_property IOSTANDARD LVCMOS33 [get_ports update]

# ---------- MMCM 锁定 (来自内部时钟管理 IP) ----------
# 在 fpga_top 中需要实例化 clock wizard 并连接 mmcm_locked 信号
# 此处为占位引脚，如果使用外部锁定指示则修改
# set_property PACKAGE_PIN X  [get_ports mmcm_locked]
# set_property IOSTANDARD LVCMOS33 [get_ports mmcm_locked]

# ---------- DAC 输出 (16-bit 并行) ----------
# 通道 A (正弦波/方波)
set_property PACKAGE_PIN C1  [get_ports {dac_out_a[0]}]
set_property PACKAGE_PIN C2  [get_ports {dac_out_a[1]}]
set_property PACKAGE_PIN C3  [get_ports {dac_out_a[2]}]
set_property PACKAGE_PIN C4  [get_ports {dac_out_a[3]}]
set_property PACKAGE_PIN D1  [get_ports {dac_out_a[4]}]
set_property PACKAGE_PIN D2  [get_ports {dac_out_a[5]}]
set_property PACKAGE_PIN D3  [get_ports {dac_out_a[6]}]
set_property PACKAGE_PIN D4  [get_ports {dac_out_a[7]}]
set_property PACKAGE_PIN E1  [get_ports {dac_out_a[8]}]
set_property PACKAGE_PIN E2  [get_ports {dac_out_a[9]}]
set_property PACKAGE_PIN E3  [get_ports {dac_out_a[10]}]
set_property PACKAGE_PIN E4  [get_ports {dac_out_a[11]}]
set_property PACKAGE_PIN F1  [get_ports {dac_out_a[12]}]
set_property PACKAGE_PIN F2  [get_ports {dac_out_a[13]}]
set_property PACKAGE_PIN F3  [get_ports {dac_out_a[14]}]
set_property PACKAGE_PIN F4  [get_ports {dac_out_a[15]}]
set_property IOSTANDARD LVCMOS33 [get_ports {dac_out_a[*]}]

# 通道 B
set_property PACKAGE_PIN G1  [get_ports {dac_out_b[0]}]
set_property PACKAGE_PIN G2  [get_ports {dac_out_b[1]}]
set_property PACKAGE_PIN G3  [get_ports {dac_out_b[2]}]
set_property PACKAGE_PIN G4  [get_ports {dac_out_b[3]}]
set_property PACKAGE_PIN H1  [get_ports {dac_out_b[4]}]
set_property PACKAGE_PIN H2  [get_ports {dac_out_b[5]}]
set_property PACKAGE_PIN H3  [get_ports {dac_out_b[6]}]
set_property PACKAGE_PIN H4  [get_ports {dac_out_b[7]}]
set_property PACKAGE_PIN J1  [get_ports {dac_out_b[8]}]
set_property PACKAGE_PIN J2  [get_ports {dac_out_b[9]}]
set_property PACKAGE_PIN J3  [get_ports {dac_out_b[10]}]
set_property PACKAGE_PIN J4  [get_ports {dac_out_b[11]}]
set_property PACKAGE_PIN K1  [get_ports {dac_out_b[12]}]
set_property PACKAGE_PIN K2  [get_ports {dac_out_b[13]}]
set_property PACKAGE_PIN K3  [get_ports {dac_out_b[14]}]
set_property PACKAGE_PIN K4  [get_ports {dac_out_b[15]}]
set_property IOSTANDARD LVCMOS33 [get_ports {dac_out_b[*]}]

# ---------- 调试输出 ----------
set_property PACKAGE_PIN L1  [get_ports {debug_status[0]}]
set_property PACKAGE_PIN L2  [get_ports {debug_status[1]}]
set_property PACKAGE_PIN L3  [get_ports {debug_status[2]}]
set_property PACKAGE_PIN L4  [get_ports {debug_status[3]}]
set_property PACKAGE_PIN M1  [get_ports {debug_status[4]}]
set_property PACKAGE_PIN M2  [get_ports {debug_status[5]}]
set_property PACKAGE_PIN M3  [get_ports {debug_status[6]}]
set_property PACKAGE_PIN M4  [get_ports {debug_status[7]}]
set_property IOSTANDARD LVCMOS33 [get_ports {debug_status[*]}]

# ============================================================================
# 时序约束
# ============================================================================
# SPI SCK 最大频率约 10.6 MHz (周期 ~94 ns)
# 约束 FPGA 内部 SPI 逻辑满足时序 (使用 clk_125m 过采样，通常无问题)

# Input Delay: 从 STM32 到 FPGA 的 SPI 信号需考虑 PCB 走线延迟
# 以下为保守值，实际需根据 PCB 走线长度调整
set_input_delay -clock sys_clk -max 5.0 [get_ports {spi_sck spi_mosi spi_cs_n update}]
set_input_delay -clock sys_clk -min 1.0 [get_ports {spi_sck spi_mosi spi_cs_n update}]

# Output Delay: FPGA 到 DAC 的时序
set_output_delay -clock sys_clk -max 5.0 [get_ports {dac_out_a[*] dac_out_b[*]}]
set_output_delay -clock sys_clk -min 1.0 [get_ports {dac_out_a[*] dac_out_b[*]}]

# ============================================================================
# 配置选项
# ============================================================================
# 未使用的 I/O 设为高阻 (降低功耗和噪声)
set_property BITSTREAM.CONFIG.UNUSEDPIN PULLNONE [current_design]

# SPI 配置模式 (根据实际 Flash 型号选择)
set_property CONFIG_MODE SPIx4 [current_design]
set_property CONFIG_VOLTAGE 3.3 [current_design]
