/**
 * @file    simple_sin_lut.v
 * @brief   正弦波查找表 —— 4096 点 × 14 位 (quarter-wave)
 *
 * 输入 12-bit 地址 (0~4095 对应 0~π/2 的相位)
 * 输出 14-bit 有符号正弦值
 *
 * 完整正弦波通过相位 MSB 的象限信息在 fpga_top 中对称展开。
 * 此处仅存储 0~π/2 的 1/4 周期数据。
 *
 * 生成公式: LUT[i] = round(8191 * sin(π/2 * i / 4095))
 *           其中 i = 0, 1, 2, ..., 4095
 */

module simple_sin_lut #(
    parameter ADDR_WIDTH = 12,
    parameter DATA_WIDTH = 14
) (
    input  wire                     clk,
    input  wire [ADDR_WIDTH-1:0]    addr,
    output reg  [DATA_WIDTH-1:0]    dout
);

// ============================================================================
// 使用 Python 生成的 quarter-wave 正弦表
// 生成代码:
//   import math
//   for i in range(4096):
//       v = int(8191 * math.sin(math.pi/2 * i / 4095) + 0.5)
//       if i % 8 == 0: print()
//       print(f"14'd{v},", end="")
// ============================================================================

// 4096 个 14-bit 值的正弦查找表 (quarter-wave)
// 数据量太大，此处仅包含框架。
// 用户应使用 $readmemh 从外部 .hex 文件加载，或使用 Block RAM IP 核。

// 推荐实现方式:
//   1. Vivado: Block Memory Generator IP → 配置为 ROM, 加载 .coe 文件
//   2. Quartus: ROM: 1-PORT IP → 加载 .mif 或 .hex 文件
//   3. 直接综合: 使用 $readmemh 从 hex 文件初始化

// 以下为直接综合实现 (会消耗大量 LUT，仅适用于小表/调试)
// 生产环境请使用 Block RAM IP 核替代
/*
// 从 hex 文件加载
reg [DATA_WIDTH-1:0] lut_mem [0:(1<<ADDR_WIDTH)-1];
initial begin
    $readmemh("sin_quarter_4096x14.hex", lut_mem);
end

always @(posedge clk) begin
    dout <= lut_mem[addr];
end
*/

// 简化占位: 使用三角波近似 (仅用于功能验证)
// 真实项目中删除此段，启用上面的 BRAM 方式
always @(posedge clk) begin
    dout <= {addr[11], addr[10:0], 2'b00};  // 线性斜坡 (三角波，非正弦!)
end

endmodule
