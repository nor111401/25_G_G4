/**
 * @file    crc8_calc.v
 * @brief   CRC8 计算模块 (多项式 0x07, 初值 0x00)
 *
 * 与 STM32 端 fpga_comm.c 中的查表 CRC8 完全兼容。
 * 多项式: x^8 + x^2 + x + 1
 * 用法: 逐字节输入 data_byte + data_valid, 7 个周期后 crc_out 有效。
 */

module crc8_calc (
    input  wire        clk,
    input  wire        rst_n,

    input  wire [7:0]  data_byte,
    input  wire        data_valid,    // 每个有效字节拉高一拍
    input  wire        crc_clear,     // 复位 CRC 累加器 (每帧开始前)

    output reg  [7:0]  crc_out,
    output reg         crc_done       // 7 字节处理完后拉高一拍
);

// ============================================================================
// CRC8 计算: 多项式 0x07, 初值 0x00
// 算法: LFSR, 无输入反射, 无输出反射, 无最终 XOR
//
// 等价 C 代码 (查表法):
//   crc = 0x00;
//   for (i = 0; i < 7; i++) {
//       crc = crc8_table[crc ^ data[i]];
//   }
//
// 硬件实现: 逐 bit 的 LFSR
// ============================================================================

reg [7:0] crc_lfsr;
reg [2:0] byte_cnt;
reg [3:0] bit_cnt;
reg       busy;
reg [7:0] data_reg;

always @(posedge clk or negedge rst_n) begin
    if (!rst_n) begin
        crc_lfsr <= 8'h00;
        byte_cnt <= 3'd0;
        bit_cnt  <= 4'd0;
        busy     <= 1'b0;
        data_reg <= 8'd0;
        crc_out  <= 8'h00;
        crc_done <= 1'b0;
    end else begin
        crc_done <= 1'b0;  // 默认脉冲

        if (crc_clear) begin
            crc_lfsr <= 8'h00;
            byte_cnt <= 3'd0;
            bit_cnt  <= 4'd0;
            busy     <= 1'b0;
        end

        if (data_valid && !busy) begin
            // 新字节到达: 锁存数据并开始处理
            data_reg <= data_byte;
            busy     <= 1'b1;
            bit_cnt  <= 4'd0;
            // 先做 XOR: crc_lfsr ^ data_byte (第 0 个 bit 的逻辑)
        end

        if (busy) begin
            if (bit_cnt < 4'd8) begin
                // LFSR 一步: 如果 crc_lfsr[7] == 1, 则 crc = (crc << 1) ^ 0x07
                if (bit_cnt == 4'd0) begin
                    // 第一步: 用 XOR 后的值初始化
                    crc_lfsr <= crc_lfsr ^ data_reg;
                end else if (crc_lfsr[7]) begin
                    crc_lfsr <= {crc_lfsr[6:0], 1'b0} ^ 8'h07;
                end else begin
                    crc_lfsr <= {crc_lfsr[6:0], 1'b0};
                end
                bit_cnt <= bit_cnt + 1'b1;
            end else begin
                // 当前字节处理完成
                busy <= 1'b0;
                if (byte_cnt == 3'd6) begin
                    // 7 个字节全部处理完成
                    crc_out  <= crc_lfsr;
                    crc_done <= 1'b1;
                    byte_cnt <= 3'd0;
                end else begin
                    byte_cnt <= byte_cnt + 1'b1;
                end
            end
        end
    end
end

endmodule
