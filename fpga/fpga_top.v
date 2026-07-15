/**
 * @file    fpga_top.v
 * @brief   FPGA 顶层模块 —— DDS 信号发生器
 *
 * 功能框图:
 *   SPI 从机 ──→ 命令解码/CRC8校验 ──→ 影子寄存器 ──[UPDATE]──→ 工作寄存器
 *                                                                      │
 *   ┌──────────────────────────────────────────────────────────────────┘
 *   │
 *   ├── DDS 相位累加器 ──→ 正弦波查找表 ──→ 幅度控制 ──→ DAC 输出 A
 *   │
 *   └── DDS 相位累加器 ──→ 方波比较器   ──→ 幅度控制 ──→ DAC 输出 B
 *
 * SPI 协议: Mode 0 (CPOL=0, CPHA=0), 8字节帧, CRC8 校验
 */

module fpga_top #(
    parameter PHASE_WIDTH   = 32,           // 相位累加器位宽
    parameter AMP_WIDTH     = 16,           // 幅度控制字位宽
    parameter LUT_ADDR_W    = 12,           // 正弦查找表地址位宽 (4096点)
    parameter LUT_DATA_W    = 14            // 正弦查找表数据位宽
) (
    // === 系统时钟 & 复位 ===
    input  wire        clk_125m,       // 125MHz 系统时钟
    input  wire        rst_n,          // 异步复位 (低有效)

    // === MMCM 锁定指示 (来自时钟管理) ===
    input  wire        mmcm_locked,    // 1 = PLL 已锁定

    // === SPI 接口 (来自 STM32) ===
    input  wire        spi_cs_n,       // 片选 (低有效)
    input  wire        spi_sck,        // 串行时钟
    input  wire        spi_mosi,       // 主机数据输出 (FPGA 输入)
    output wire        spi_miso,       // 从机数据输出 (FPGA 输出)

    // === UPDATE 信号 ===
    input  wire        update,         // 上升沿: 影子寄存器 → 工作寄存器

    // === DAC 输出 ===
    output wire [AMP_WIDTH-1:0] dac_out_a,  // 通道 A (正弦波/方波)
    output wire [AMP_WIDTH-1:0] dac_out_b,  // 通道 B

    // === 调试输出 ===
    output wire [7:0]  debug_status    // 状态寄存器值
);

// ============================================================================
// CRC8 计算 (组合逻辑, 多项式 0x07, 初值 0x00)
// ============================================================================
function [7:0] crc8_byte;
    input [7:0] crc_in;
    input [7:0] data_in;
    reg [7:0] d;
    integer k;
    begin
        d = crc_in ^ data_in;
        for (k = 0; k < 8; k = k + 1) begin
            if (d[7])
                d = {d[6:0], 1'b0} ^ 8'h07;
            else
                d = {d[6:0], 1'b0};
        end
        crc8_byte = d;
    end
endfunction

// ============================================================================
// SPI 从机状态机
// ============================================================================
// CPOL=0, CPHA=0: SCK 空闲低，上升沿采样，下降沿驱动 MISO
// 第一个 MISO 位需要在 CS 拉低时立即准备好

localparam FRAME_HEADER = 8'hA5;
localparam CMD_FTW      = 8'h01;
localparam CMD_AMP_A    = 8'h02;
localparam CMD_AMP_B    = 8'h03;
localparam CMD_CONTROL  = 8'h04;
localparam CMD_PHASE    = 8'h05;
localparam CMD_CLEAR    = 8'h06;
localparam CMD_READ     = 8'h80;

// 同步化输入
reg sck_r0, sck_r1, sck_r2;
reg cs_n_r0, cs_n_r1;
reg mosi_r0, mosi_r1;

always @(posedge clk_125m) begin
    {sck_r2, sck_r1, sck_r0} <= {sck_r1, sck_r0, spi_sck};
    {cs_n_r1, cs_n_r0}       <= {cs_n_r0, spi_cs_n};
    {mosi_r1, mosi_r0}       <= {mosi_r0, spi_mosi};
end

wire sck_rise = (sck_r1 && !sck_r2);
wire sck_fall = (!sck_r1 && sck_r2);
wire cs_active  = !cs_n_r0;           // CS 有效 (低)
wire cs_just_off = cs_n_r0 && !cs_n_r1; // CS 刚释放

// 位/字节计数
reg [2:0] bit_cnt;    // 0-7
reg [2:0] byte_idx;   // 0-7

always @(posedge clk_125m or negedge rst_n) begin
    if (!rst_n) begin
        bit_cnt  <= 0;
        byte_idx <= 0;
    end else if (!cs_active) begin
        // CS 空闲
        bit_cnt  <= 0;
        byte_idx <= 0;
    end else if (sck_rise) begin
        if (bit_cnt == 7) begin
            bit_cnt  <= 0;
            byte_idx <= byte_idx + 1'b1;
        end else begin
            bit_cnt <= bit_cnt + 1'b1;
        end
    end
end

// MOSI 移位寄存器 (上升沿采样)
reg [7:0] rx_shift;
always @(posedge clk_125m) begin
    if (!cs_active)
        rx_shift <= 0;
    else if (sck_rise)
        rx_shift <= {rx_shift[6:0], mosi_r0};  // MSB first
end

// 接收缓冲区 (每个字节完成后锁存)
reg [7:0] rx_buf [0:7];
integer bi;
always @(posedge clk_125m) begin
    if (!cs_active) begin
        for (bi = 0; bi < 8; bi = bi + 1)
            rx_buf[bi] <= 0;
    end else if (sck_rise && bit_cnt == 7) begin
        // 字节完成: 锁存 (注意 bit_cnt=7 时 rx_shift 还没更新第 8 个 bit)
        // 实际上在 sck_rise 时采样，所以此时 rx_shift 包含 [6:0] old + mosi_r0 new
        // 但这还是 7 个 old + 1 个 new，应该是完整的 8 bits
        // 简化: 在 bit_cnt=7 的 sck_rise 后一个周期锁存
    end
end

// 改为在 sck_rise 且 bit_cnt=7 (即第 8 个 bit) 的下一个周期锁存
// 此时 rx_shift 已更新为完整 8 bits
reg [7:0] rx_last_byte;
always @(posedge clk_125m) begin
    if (sck_rise && bit_cnt == 7)
        rx_last_byte <= {rx_shift[6:0], mosi_r0};
end

// 在下一个字节开始时保存上一个字节
always @(posedge clk_125m) begin
    if (cs_active && sck_rise && bit_cnt == 7)
        rx_buf[byte_idx] <= {rx_shift[6:0], mosi_r0};
end

// ============================================================================
// 帧接收、CRC8 校验、命令执行
// ============================================================================

// CRC8 逐字节计算 (组合逻辑, 延迟 7 级)
wire [7:0] crc_step [0:7];
assign crc_step[0] = crc8_byte(8'h00, rx_buf[0]);
assign crc_step[1] = crc8_byte(crc_step[0], rx_buf[1]);
assign crc_step[2] = crc8_byte(crc_step[1], rx_buf[2]);
assign crc_step[3] = crc8_byte(crc_step[2], rx_buf[3]);
assign crc_step[4] = crc8_byte(crc_step[3], rx_buf[4]);
assign crc_step[5] = crc8_byte(crc_step[4], rx_buf[5]);
assign crc_step[6] = crc8_byte(crc_step[5], rx_buf[6]);
// crc_step[7] 是 7 字节后的最终 CRC8 值

wire crc_ok    = (crc_step[6] == rx_buf[7]);
wire header_ok = (rx_buf[0] == FRAME_HEADER);
wire frame_ok  = header_ok && crc_ok;

// 命令字及数据提取
wire [7:0]  cmd  = rx_buf[1];
wire [31:0] data = {rx_buf[2], rx_buf[3], rx_buf[4], rx_buf[5]};
wire [7:0]  seq  = rx_buf[6];

// ============================================================================
// 影子寄存器 (SPI 写入，UPDATE 前不生效)
// ============================================================================
reg [31:0] shdw_ftw;
reg [15:0] shdw_amp_a;
reg [15:0] shdw_amp_b;
reg [31:0] shdw_phase;
reg [4:0]  shdw_ctrl;

always @(posedge clk_125m or negedge rst_n) begin
    if (!rst_n) begin
        shdw_ftw   <= 0;
        shdw_amp_a <= 0;
        shdw_amp_b <= 0;
        shdw_phase <= 0;
        shdw_ctrl  <= 0;
    end else if (cs_just_off && frame_ok) begin
        // 帧 CRC 校验通过: 解码命令
        case (cmd)
            CMD_FTW:     shdw_ftw   <= data;
            CMD_AMP_A:   shdw_amp_a <= data[15:0];
            CMD_AMP_B:   shdw_amp_b <= data[15:0];
            CMD_CONTROL: shdw_ctrl  <= data[4:0];
            CMD_PHASE:   shdw_phase <= data;
            CMD_CLEAR: begin
                shdw_ftw   <= 0;
                shdw_amp_a <= 0;
                shdw_amp_b <= 0;
                shdw_phase <= 0;
                shdw_ctrl  <= 0;
            end
            default: ; // 未知命令，忽略
        endcase
    end
end

// ============================================================================
// UPDATE 同步: 影子寄存器 → 工作寄存器
// ============================================================================
reg update_r0, update_r1;
always @(posedge clk_125m) begin
    {update_r1, update_r0} <= {update_r0, update};
end
wire update_rise = update_r0 && !update_r1;

reg [31:0] work_ftw;
reg [15:0] work_amp_a;
reg [15:0] work_amp_b;
reg [31:0] work_phase;
reg [4:0]  work_ctrl;

always @(posedge clk_125m or negedge rst_n) begin
    if (!rst_n) begin
        work_ftw   <= 0;
        work_amp_a <= 0;
        work_amp_b <= 0;
        work_phase <= 0;
        work_ctrl  <= 0;
    end else if (update_rise) begin
        work_ftw   <= shdw_ftw;
        work_amp_a <= shdw_amp_a;
        work_amp_b <= shdw_amp_b;
        work_phase <= shdw_phase;
        work_ctrl  <= shdw_ctrl;
    end
end

// ============================================================================
// 状态寄存器
// ============================================================================
// [0] READY         [1] MMCM_LOCKED   [2] CRC_ERROR
// [3] COMMAND_ERROR [4] OUTPUT_ENABLED [7:5] 保留

reg cmd_valid;
always @(*) begin
    case (cmd)
        CMD_FTW, CMD_AMP_A, CMD_AMP_B, CMD_CONTROL,
        CMD_PHASE, CMD_CLEAR, CMD_READ: cmd_valid = 1'b1;
        default: cmd_valid = 1'b0;
    endcase
end

wire command_err = cs_just_off && frame_ok && !cmd_valid;

reg crc_err_latched;
reg command_err_latched;
always @(posedge clk_125m or negedge rst_n) begin
    if (!rst_n) begin
        crc_err_latched    <= 0;
        command_err_latched <= 0;
    end else begin
        if (cs_just_off) begin
            crc_err_latched    <= !crc_ok;
            command_err_latched <= header_ok && (command_err || !cmd_valid);
        end
    end
end

wire [7:0] status_sig;
assign status_sig[0] = 1'b1;                               // READY
assign status_sig[1] = mmcm_locked;                         // MMCM_LOCKED
assign status_sig[2] = crc_err_latched;                     // CRC_ERROR
assign status_sig[3] = command_err_latched;                 // COMMAND_ERROR
assign status_sig[4] = work_ctrl[0];                        // OUTPUT_ENABLED
assign status_sig[7:5] = 3'b000;

assign debug_status = status_sig;

// ============================================================================
// MISO 响应 (读命令)
// ============================================================================
// 读命令: STM32 发送 {0xA5, 0x80, 0x00, 0x00, 0x00, 0x00, seq, crc}
// FPGA 在 MISO 上返回: {0xA5, 0x80, 0x00, 0x00, 0x00, status, seq, crc}
// MISO 在 SCK 下降沿变化，MSB first

// 读命令标志: 收到合法读命令后置位，直到下一帧 CS 释放后清除
reg read_active;
always @(posedge clk_125m or negedge rst_n) begin
    if (!rst_n)
        read_active <= 0;
    else if (cs_just_off)
        read_active <= 0;
    else if (cs_active && byte_idx == 1 && rx_buf[0] == FRAME_HEADER && rx_buf[1] == CMD_READ)
        read_active <= 1;
end

// 构造 MISO 响应帧
wire [7:0] miso_resp [0:6];
assign miso_resp[0] = FRAME_HEADER;
assign miso_resp[1] = CMD_READ;
assign miso_resp[2] = 8'h00;
assign miso_resp[3] = 8'h00;
assign miso_resp[4] = 8'h00;
assign miso_resp[5] = status_sig;
assign miso_resp[6] = rx_buf[6];  // 回传 seq

// 组合逻辑 CRC8 for MISO 响应
wire [7:0] miso_crc_0 = crc8_byte(8'h00, miso_resp[0]);
wire [7:0] miso_crc_1 = crc8_byte(miso_crc_0, miso_resp[1]);
wire [7:0] miso_crc_2 = crc8_byte(miso_crc_1, miso_resp[2]);
wire [7:0] miso_crc_3 = crc8_byte(miso_crc_2, miso_resp[3]);
wire [7:0] miso_crc_4 = crc8_byte(miso_crc_3, miso_resp[4]);
wire [7:0] miso_crc_5 = crc8_byte(miso_crc_4, miso_resp[5]);
wire [7:0] miso_crc_6 = crc8_byte(miso_crc_5, miso_resp[6]);
assign miso_resp[7] = miso_crc_6;

// MISO 输出 (在 SCK 下降沿换数据，或 CS 拉低时立即准备 MSB)
reg [7:0] miso_shift;
always @(posedge clk_125m) begin
    if (!cs_active) begin
        miso_shift <= miso_resp[0];  // 预先加载第一个字节
    end else if (read_active) begin
        if (sck_fall) begin
            // 下降沿移位: 输出下一个 bit (MSB first)
            if (bit_cnt == 7) begin
                // 当前字节末尾, 加载下一个字节
                if (byte_idx < 7)
                    miso_shift <= miso_resp[byte_idx + 1];
                else
                    miso_shift <= 0;
            end else begin
                miso_shift <= {miso_shift[6:0], 1'b0};
            end
        end
    end
end

// MISO 输出引脚
assign spi_miso = (cs_active && read_active) ? miso_shift[7] : 1'bz;

// ============================================================================
// DDS 相位累加器 + 正弦查找表 (简化实现)
// ============================================================================
// DDS 公式: f_out = FTW × f_clk / 2^32
// 相位累加器每个时钟周期加 FTW

reg [31:0] phase_acc_a;
reg [31:0] phase_acc_b;

wire dds_enabled = work_ctrl[0];     // OUTPUT_ENABLE
wire square_wave = work_ctrl[1];     // WAVE_SQUARE
wire phase_clr   = work_ctrl[2];     // PHASE_CLEAR
wire ch_a_en     = work_ctrl[3];     // CHANNEL_A_EN
wire ch_b_en     = work_ctrl[4];     // CHANNEL_B_EN

// 通道 A 相位累加器
always @(posedge clk_125m or negedge rst_n) begin
    if (!rst_n)
        phase_acc_a <= 0;
    else if (!dds_enabled || phase_clr)
        phase_acc_a <= 0;
    else if (ch_a_en)
        phase_acc_a <= phase_acc_a + work_ftw;
end

// 通道 B 相位累加器 (可与 A 独立相位偏移)
always @(posedge clk_125m or negedge rst_n) begin
    if (!rst_n)
        phase_acc_b <= 0;
    else if (!dds_enabled || phase_clr)
        phase_acc_b <= 0;
    else if (ch_b_en)
        phase_acc_b <= phase_acc_b + work_ftw + work_phase;
end

// ============================================================================
// 正弦查找表 (简化: quarter-wave + 对称展开)
// ============================================================================
// 这里用简化的 ROM 实现。实际综合时建议使用 Block RAM。
// 相位 MSB 12 bits 用于查表寻址
wire [11:0] lut_addr_a = phase_acc_a[31:20];
wire [11:0] lut_addr_b = phase_acc_b[31:20];

// 简化: 使用相位高位直接生成类正弦输出
// 相位 [31:30] 确定象限, [29:18] 用于查表
// 完整实现请替换为实际的正弦 LUT IP 核

// 简化的正弦近似 (基于相位 MSB):
// 使用三角形波近似 + 整形, 实际应用中替换为 BRAM LUT
wire [11:0] phase_trunc_a = phase_acc_a[31:20];
wire [11:0] phase_trunc_b = phase_acc_b[31:20];

// 象限解码
wire [1:0] quadrant_a = phase_acc_a[31:30];
wire [1:0] quadrant_b = phase_acc_b[31:30];

// 简化正弦波生成 (请替换为实际 LUT)
// 使用相位高位的线性映射作为近似
// 实际输出 = LUT[地址] (此处为占位实现)
wire [13:0] sin_val_a;  // 14-bit signed
wire [13:0] sin_val_b;

// 占位: 用 quarter-wave 三角波近似
// 实际应用中使用真正的正弦 LUT
wire [11:0] lut_in_a = (quadrant_a[1]) ? ~phase_trunc_a : phase_trunc_a;
wire [11:0] lut_in_b = (quadrant_b[1]) ? ~phase_trunc_b : phase_trunc_b;

// 简化的 "正弦" LUT (实际项目中替换为真正的正弦查找表)
// 这里提供结构框架, 用户填入实际 ROM 初始化数据
simple_sin_lut #(
    .ADDR_WIDTH(12),
    .DATA_WIDTH(14)
) u_lut_a (
    .clk     (clk_125m),
    .addr    (lut_in_a),
    .dout    (sin_val_a)
);

simple_sin_lut #(
    .ADDR_WIDTH(12),
    .DATA_WIDTH(14)
) u_lut_b (
    .clk     (clk_125m),
    .addr    (lut_in_b),
    .dout    (sin_val_b)
);

// 方波 vs 正弦波选择
wire [13:0] wave_a, wave_b;
assign wave_a = square_wave ? (phase_acc_a[31] ? 14'h2000 : 14'h1FFF) : sin_val_a;
assign wave_b = square_wave ? (phase_acc_b[31] ? 14'h2000 : 14'h1FFF) : sin_val_b;

// ============================================================================
// 幅度控制
// ============================================================================
// 输出 = sin_val × amp / 65535
// 简化: 使用乘法器的 MSB 截断
wire [29:0] mult_a = {1'b0, wave_a[13:0]} * {1'b0, work_amp_a};   // 14b × 16b = 30b
wire [29:0] mult_b = {1'b0, wave_b[13:0]} * {1'b0, work_amp_b};

// 取高 16 位作为输出 (相当于除以 65535 的整数近似)
wire [15:0] dac_val_a = dds_enabled ? mult_a[29:14] : 16'd0;
wire [15:0] dac_val_b = dds_enabled ? mult_b[29:14] : 16'd0;

assign dac_out_a = dac_val_a;
assign dac_out_b = dac_val_b;

endmodule
