/**
 * @file    fpga_spi_slave.v
 * @brief   FPGA SPI 从机 + DDS 控制寄存器 —— 与 STM32 fpga_comm 协议匹配
 *
 * 协议概述（详见 STM32 端 fpga_comm.h）：
 *   SPI Mode 0 (CPOL=0, CPHA=0): SCK 空闲低，上升沿采样，下降沿移位
 *   每帧 8 字节，MSB first：
 *     Byte 0: 帧头 0xA5
 *     Byte 1: 命令字
 *     Byte 2~5: 32-bit DATA (MSB first)
 *     Byte 6: Sequence Number
 *     Byte 7: CRC8 (多项式 0x07, 初值 0x00, 覆盖 Byte0~Byte6)
 *
 *   CS_N 拉低 → 传输 8 字节 → CS_N 拉高
 *   UPDATE 上升沿: 影子寄存器 → 工作寄存器
 *
 *   读命令 (CMD=0x80): FPGA 在 MISO 上返回 8 字节状态帧
 */

module fpga_spi_slave #(
    parameter DDS_CLK_HZ       = 125_000_000,   // DDS 系统时钟
    parameter PHASE_ACCUM_BITS = 32             // 相位累加器位宽
) (
    // === 系统 ===
    input  wire        clk,           // 系统时钟 (125MHz)
    input  wire        rst_n,         // 异步复位，低有效

    // === SPI 接口 ===
    input  wire        spi_cs_n,      // 片选，低有效
    input  wire        spi_sck,       // 串行时钟
    input  wire        spi_mosi,      // 主机输出 → 从机输入
    output reg         spi_miso,      // 从机输出 → 主机输入

    // === 控制信号 ===
    input  wire        update,        // 上升沿锁存影子寄存器到工作寄存器

    // === DDS 输出接口 (连接到 DDS 核心) ===
    output wire [31:0] dds_ftw,       // 频率控制字
    output wire [15:0] dds_amp_a,     // 通道 A 幅度
    output wire [15:0] dds_amp_b,     // 通道 B 幅度
    output wire [31:0] dds_phase,     // 相位控制字
    output wire [4:0]  dds_ctrl,      // 控制寄存器
    //   [0] OUTPUT_ENABLE
    //   [1] WAVE_SQUARE
    //   [2] PHASE_CLEAR
    //   [3] CHANNEL_A_EN
    //   [4] CHANNEL_B_EN

    // === 状态输出 ===
    output wire        mmcm_locked_i, // 外部 MMCM 锁定信号输入
    output wire [7:0]  fpga_status    // 状态寄存器 (调试用)
);

// ============================================================================
// 命令字定义 (与 STM32 fpga_comm.h 一致)
// ============================================================================
localparam CMD_FTW        = 8'h01;
localparam CMD_AMP_A      = 8'h02;
localparam CMD_AMP_B      = 8'h03;
localparam CMD_CONTROL    = 8'h04;
localparam CMD_PHASE      = 8'h05;
localparam CMD_CLEAR      = 8'h06;
localparam CMD_READ_STATE = 8'h80;

localparam FRAME_HEADER   = 8'hA5;

// 控制寄存器位
localparam CTRL_OUTPUT_ENABLE = 0;
localparam CTRL_WAVE_SQUARE   = 1;
localparam CTRL_PHASE_CLEAR   = 2;
localparam CTRL_CHANNEL_A_EN  = 3;
localparam CTRL_CHANNEL_B_EN  = 4;

// ============================================================================
// SPI 接收状态机
// ============================================================================
// CPOL=0, CPHA=0: SCK 空闲为低，在 SCK 上升沿采样 MOSI，下降沿更新 MISO
// 这里采样用系统时钟打两拍同步 + 边沿检测

reg spi_sck_r0, spi_sck_r1, spi_sck_r2;
reg spi_cs_n_r0, spi_cs_n_r1;
reg spi_mosi_r0, spi_mosi_r1;

wire sck_rising, sck_falling;
wire cs_rising;   // CS 释放 (传输结束)

always @(posedge clk or negedge rst_n) begin
    if (!rst_n) begin
        spi_sck_r0  <= 1'b0;
        spi_sck_r1  <= 1'b0;
        spi_sck_r2  <= 1'b0;
        spi_cs_n_r0 <= 1'b1;
        spi_cs_n_r1 <= 1'b1;
        spi_mosi_r0 <= 1'b0;
        spi_mosi_r1 <= 1'b0;
    end else begin
        // 两级同步 + 历史
        spi_sck_r0  <= spi_sck;
        spi_sck_r1  <= spi_sck_r0;
        spi_sck_r2  <= spi_sck_r1;

        spi_cs_n_r0 <= spi_cs_n;
        spi_cs_n_r1 <= spi_cs_n_r0;

        spi_mosi_r0 <= spi_mosi;
        spi_mosi_r1 <= spi_mosi_r0;
    end
end

assign sck_rising  = (spi_sck_r1 == 1'b1) && (spi_sck_r2 == 1'b0);
assign sck_falling = (spi_sck_r1 == 1'b0) && (spi_sck_r2 == 1'b1);
assign cs_rising   = (spi_cs_n_r1 == 1'b1) && (spi_cs_n_r0 == 1'b1) && (spi_cs_n_r1 != spi_cs_n_r0);
// 修正: cs_rising = cs_n 从 0 变 1
// 实际上因为两级同步，用 r0 的上升沿即可

// 简化: cs 释放检测
wire cs_release;
assign cs_release = (spi_cs_n_r0 == 1'b1) && (spi_cs_n_r1 == 1'b0);

// ============================================================================
// 位计数器 & 字节计数器
// ============================================================================
reg [2:0]  bit_cnt;      // 0~7, 当前字节内的位计数
reg [2:0]  byte_cnt;     // 0~7, 当前帧内的字节计数
reg        frame_active; // 正在接收一帧

always @(posedge clk or negedge rst_n) begin
    if (!rst_n) begin
        bit_cnt      <= 3'd0;
        byte_cnt     <= 3'd0;
        frame_active <= 1'b0;
    end else begin
        if (spi_cs_n_r0 == 1'b1) begin
            // CS 未选中: 空闲
            bit_cnt      <= 3'd0;
            byte_cnt     <= 3'd0;
            frame_active <= 1'b0;
        end else if (sck_rising && !frame_active) begin
            // 第一个 SCK 上升沿: 开始接收
            bit_cnt      <= 3'd1;      // 已收到 bit 0 (MSB)
            byte_cnt     <= 3'd0;
            frame_active <= 1'b1;
        end else if (sck_rising && frame_active) begin
            if (bit_cnt == 3'd7) begin
                // 当前字节收完 (bit 0~7 = 8 bits)
                bit_cnt  <= 3'd0;
                byte_cnt <= byte_cnt + 1'b1;
            end else begin
                bit_cnt <= bit_cnt + 1'b1;
            end
        end
    end
end

// ============================================================================
// 移位寄存器: 接收 MOSI 数据
// ============================================================================
reg [7:0] rx_shift_reg;     // 当前正在接收的字节
reg [7:0] rx_buf [0:7];     // 已接收完成的 8 个字节
reg       rx_byte_done;     // 刚完成一个字节的接收

always @(posedge clk or negedge rst_n) begin
    if (!rst_n) begin
        rx_shift_reg <= 8'd0;
        rx_byte_done <= 1'b0;
    end else begin
        rx_byte_done <= 1'b0;

        if (spi_cs_n_r0 == 1'b1) begin
            rx_shift_reg <= 8'd0;
        end else if (sck_rising) begin
            // 上升沿采样 MOSI, MSB first
            rx_shift_reg <= {rx_shift_reg[6:0], spi_mosi_r0};
        end

        // 字节接收完成 (在最后一个 bit 采样后)
        if (sck_rising && (bit_cnt == 3'd7)) begin
            rx_byte_done <= 1'b1;
        end
    end
end

// 存储接收到的各个字节
genvar gi;
generate
    for (gi = 0; gi < 8; gi = gi + 1) begin : gen_rx_buf
        always @(posedge clk or negedge rst_n) begin
            if (!rst_n) begin
                rx_buf[gi] <= 8'd0;
            end else if (rx_byte_done && (byte_cnt == gi)) begin
                // 在字节收完的下一个周期存入 (此时 rx_shift_reg 已完成移位)
                rx_buf[gi] <= {rx_shift_reg[6:0], spi_mosi_r0};
            end
        end
    end
endgenerate

// ============================================================================
// MISO 发送逻辑 (仅在读命令时返回数据)
// ============================================================================
// 读命令 (0x80): FPGA 在下一帧的前 8 字节通过 MISO 返回状态
// MISO 在 SCK 下降沿更新, MSB first

reg  [7:0] miso_shift_reg;
wire [7:0] miso_tx_data;
reg        is_read_cmd;       // 当前是否为读命令响应帧
reg  [7:0] read_cmd_byte_cnt; // 读命令响应时的字节计数

// 读命令检测: 收到 CMD=0x80 的有效帧
reg  cmd_is_read;
always @(posedge clk or negedge rst_n) begin
    if (!rst_n) begin
        cmd_is_read <= 1'b0;
    end else if (cs_release && frame_active) begin
        // 帧结束: 检查是否是读命令 (帧头有效 + CMD=0x80)
        if ((rx_buf[0] == FRAME_HEADER) && (rx_buf[1] == CMD_READ_STATE)) begin
            cmd_is_read <= 1'b1;
        end else begin
            cmd_is_read <= 1'b0;
        end
    end
end

// 读命令响应帧的 MISO 数据准备
// 返回格式: [0xA5, 0x80, 0x00, 0x00, 0x00, STATUS, SEQ, CRC8]
wire [7:0] miso_frame [0:7];
assign miso_frame[0] = FRAME_HEADER;
assign miso_frame[1] = CMD_READ_STATE;
assign miso_frame[2] = 8'h00;
assign miso_frame[3] = 8'h00;
assign miso_frame[4] = 8'h00;
assign miso_frame[5] = fpga_status;   // 状态寄存器
assign miso_frame[6] = rx_buf[6];      // 回传 sequence number
// CRC8 在下面单独计算
wire [7:0] miso_crc_in [0:6];
assign miso_crc_in[0] = miso_frame[0];
assign miso_crc_in[1] = miso_frame[1];
assign miso_crc_in[2] = miso_frame[2];
assign miso_crc_in[3] = miso_frame[3];
assign miso_crc_in[4] = miso_frame[4];
assign miso_crc_in[5] = miso_frame[5];
assign miso_crc_in[6] = miso_frame[6];

// MISO 移位寄存器
always @(posedge clk or negedge rst_n) begin
    if (!rst_n) begin
        miso_shift_reg <= 8'h00;
    end else if (spi_cs_n_r0 == 1'b1) begin
        // CS 释放: 空闲
        miso_shift_reg <= 8'h00;
    end else if (cmd_is_read && sck_falling) begin
        // SCK 下降沿: 更新 MISO (下一个上升沿主机采样)
        if (bit_cnt == 3'd7) begin
            // 当前字节即将完成, 加载下一个字节
            miso_shift_reg <= (byte_cnt < 3'd7) ? miso_frame[byte_cnt + 1] : 8'h00;
        end else begin
            miso_shift_reg <= {miso_shift_reg[6:0], 1'b0};  // 左移, MSB first
        end
    end else if (cmd_is_read && sck_rising && !frame_active) begin
        // 读命令后第一帧的第一个 SCK: 加载第一个字节
        // 实际上在 cs_n 拉低的第一个 SCK 前就该准备好 MSB
    end
end

// MISO 输出 (在 SCK 下降沿更新后)
always @(posedge clk or negedge rst_n) begin
    if (!rst_n) begin
        spi_miso <= 1'b0;
    end else if (spi_cs_n_r0 == 1'b1) begin
        spi_miso <= 1'b0;  // 释放总线
    end else if (cmd_is_read) begin
        spi_miso <= miso_shift_reg[7];  // 发送 MSB
    end else begin
        spi_miso <= 1'b0;
    end
end

// ============================================================================
// CRC8 校验模块 (多项式 0x07, 初值 0x00)
// ============================================================================
// 计算 7 字节 (Byte 0~6) 的 CRC8
function [7:0] crc8_calc;
    input [7:0] data [0:6];
    reg [7:0] crc;
    integer i, j;
    begin
        crc = 8'h00;
        for (i = 0; i < 7; i = i + 1) begin
            crc = crc ^ data[i];
            for (j = 0; j < 8; j = j + 1) begin
                if (crc[7])
                    crc = (crc << 1) ^ 8'h07;
                else
                    crc = crc << 1;
            end
        end
        crc8_calc = crc;
    end
endfunction

// 接收帧的 CRC8 验证
wire [7:0] rx_crc_calc;
wire [7:0] rx_data_for_crc [0:6];
assign rx_data_for_crc[0] = rx_buf[0];
assign rx_data_for_crc[1] = rx_buf[1];
assign rx_data_for_crc[2] = rx_buf[2];
assign rx_data_for_crc[3] = rx_buf[3];
assign rx_data_for_crc[4] = rx_buf[4];
assign rx_data_for_crc[5] = rx_buf[5];
assign rx_data_for_crc[6] = rx_buf[6];

assign rx_crc_calc = crc8_calc(rx_data_for_crc);

// 帧有效性
reg frame_valid;
reg crc_error;
reg header_error;

always @(posedge clk or negedge rst_n) begin
    if (!rst_n) begin
        frame_valid  <= 1'b0;
        crc_error    <= 1'b0;
        header_error <= 1'b0;
    end else if (cs_release && frame_active) begin
        // 帧结束，验证
        header_error <= (rx_buf[0] != FRAME_HEADER);
        crc_error    <= (rx_crc_calc != rx_buf[7]);
        frame_valid  <= (rx_buf[0] == FRAME_HEADER) && (rx_crc_calc == rx_buf[7]);
    end else begin
        frame_valid  <= 1'b0;
        crc_error    <= 1'b0;
        header_error <= 1'b0;
    end
end

// ============================================================================
// 命令解码 & 影子寄存器更新
// ============================================================================
reg [31:0] shadow_ftw;
reg [15:0] shadow_amp_a;
reg [15:0] shadow_amp_b;
reg [31:0] shadow_phase;
reg [4:0]  shadow_ctrl;

always @(posedge clk or negedge rst_n) begin
    if (!rst_n) begin
        shadow_ftw    <= 32'd0;
        shadow_amp_a  <= 16'd0;
        shadow_amp_b  <= 16'd0;
        shadow_phase  <= 32'd0;
        shadow_ctrl   <= 5'd0;
    end else if (cs_release && frame_valid) begin
        // 帧校验通过: 根据命令字更新对应影子寄存器
        // DATA = {rx_buf[2], rx_buf[3], rx_buf[4], rx_buf[5]} (MSB first)
        case (rx_buf[1])
            CMD_FTW:    shadow_ftw   <= {rx_buf[2], rx_buf[3], rx_buf[4], rx_buf[5]};
            CMD_AMP_A:  shadow_amp_a <= {rx_buf[4], rx_buf[5]};  // 低 16 位有效
            CMD_AMP_B:  shadow_amp_b <= {rx_buf[4], rx_buf[5]};
            CMD_CONTROL:shadow_ctrl  <= rx_buf[5][4:0];          // 低 5 位有效
            CMD_PHASE:  shadow_phase <= {rx_buf[2], rx_buf[3], rx_buf[4], rx_buf[5]};
            CMD_CLEAR: begin
                // 清除命令: 复位所有影子寄存器
                shadow_ftw   <= 32'd0;
                shadow_amp_a <= 16'd0;
                shadow_amp_b <= 16'd0;
                shadow_phase <= 32'd0;
                shadow_ctrl  <= 5'd0;
            end
            default: /* 未知命令, 忽略 */ ;
        endcase
    end
end

// ============================================================================
// UPDATE 同步: 影子寄存器 → 工作寄存器
// ============================================================================
// 在 update 信号上升沿，将影子寄存器的值锁存到工作寄存器
reg update_r0, update_r1;
wire update_rising;

always @(posedge clk or negedge rst_n) begin
    if (!rst_n) begin
        update_r0 <= 1'b0;
        update_r1 <= 1'b0;
    end else begin
        update_r0 <= update;
        update_r1 <= update_r0;
    end
end

assign update_rising = (update_r0 == 1'b1) && (update_r1 == 1'b0);

reg [31:0] active_ftw;
reg [15:0] active_amp_a;
reg [15:0] active_amp_b;
reg [31:0] active_phase;
reg [4:0]  active_ctrl;

always @(posedge clk or negedge rst_n) begin
    if (!rst_n) begin
        active_ftw   <= 32'd0;
        active_amp_a <= 16'd0;
        active_amp_b <= 16'd0;
        active_phase <= 32'd0;
        active_ctrl  <= 5'd0;
    end else if (update_rising) begin
        active_ftw   <= shadow_ftw;
        active_amp_a <= shadow_amp_a;
        active_amp_b <= shadow_amp_b;
        active_phase <= shadow_phase;
        active_ctrl  <= shadow_ctrl;
    end
end

// ============================================================================
// 工作寄存器输出
// ============================================================================
assign dds_ftw    = active_ftw;
assign dds_amp_a  = active_amp_a;
assign dds_amp_b  = active_amp_b;
assign dds_phase  = active_phase;
assign dds_ctrl   = active_ctrl;

// ============================================================================
// 状态寄存器
// ============================================================================
// Bit 0: READY         — FPGA 就绪 (始终为 1 表示可接收命令)
// Bit 1: MMCM_LOCKED   — 时钟 PLL 锁定
// Bit 2: CRC_ERROR     — 上一帧 CRC 错误
// Bit 3: COMMAND_ERROR — 未知命令或帧头错误
// Bit 4: OUTPUT_ENABLED— 当前输出是否使能 (工作寄存器值)
// Bit 5~7: 保留

reg command_error;
always @(posedge clk or negedge rst_n) begin
    if (!rst_n) begin
        command_error <= 1'b0;
    end else if (cs_release && frame_valid) begin
        // 检查命令是否有效
        case (rx_buf[1])
            CMD_FTW, CMD_AMP_A, CMD_AMP_B, CMD_CONTROL,
            CMD_PHASE, CMD_CLEAR, CMD_READ_STATE: command_error <= 1'b0;
            default: command_error <= 1'b1;
        endcase
    end
end

// 状态字节
reg [7:0] status_reg;
always @(posedge clk or negedge rst_n) begin
    if (!rst_n) begin
        status_reg <= 8'h01;  // Bit 0 = READY
    end else begin
        status_reg[0] <= 1'b1;                          // READY
        status_reg[1] <= mmcm_locked_i;                  // MMCM_LOCKED
        status_reg[2] <= crc_error;                      // CRC_ERROR (脉冲)
        status_reg[3] <= command_error | header_error;   // COMMAND_ERROR
        status_reg[4] <= active_ctrl[CTRL_OUTPUT_ENABLE]; // OUTPUT_ENABLED
        status_reg[7:5] <= 3'b000;                       // 保留
    end
end

assign fpga_status = status_reg;

// ============================================================================
// MISO 帧 CRC8 计算 (用于读命令响应)
// ============================================================================
wire [7:0] miso_crc_out;
assign miso_crc_out = crc8_calc(miso_crc_in);
assign miso_frame[7] = miso_crc_out;

endmodule
