/**
 * @file    clk_wiz_wrapper.v
 * @brief   Vivado Clocking Wizard 包装模块
 *
 * 使用方式:
 *   1. Vivado → IP Catalog → Clocking Wizard
 *   2. 配置:
 *      - Input: 开发板晶振频率 (例如 50 MHz / 100 MHz)
 *      - Output: clk_125m = 125.000 MHz
 *      - ✓ LOCKED output
 *      - ✓ RESET input
 *   3. 生成的 IP 命名为 clk_wiz_0
 *   4. 在本文件中取消注释对应的实例化代码
 *
 * 如果开发板已有 125MHz 晶振直接接入，可跳过此模块。
 */

module clk_wiz_wrapper (
    input  wire  clk_board,     // 开发板晶振输入
    input  wire  rst_n_board,   // 开发板复位
    output wire  clk_125m,      // 125MHz DDS 时钟
    output wire  mmcm_locked    // PLL 锁定指示
);

// ============================================================================
// 实例化 Vivado Clocking Wizard IP
// 用法: 在 Vivado 中生成 IP 后，取消下面的注释
// ============================================================================

/*
clk_wiz_0 u_clk_wiz (
    .clk_in1    (clk_board),      // 开发板晶振
    .resetn     (rst_n_board),     // 复位 (高有效? 看 IP 配置)
    .clk_out1   (clk_125m),        // 125 MHz 输出
    .locked     (mmcm_locked)      // PLL 锁定
);
*/

// 如果没有 Clocking Wizard IP，直接旁路 (假设晶振 = 125MHz):
assign clk_125m    = clk_board;
assign mmcm_locked = 1'b1;         // 无 PLL，恒为 "锁定"

endmodule
