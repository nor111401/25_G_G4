#!/usr/bin/env python3
"""
生成 DDS 正弦波查找表初始化文件

用法:
  python gen_sin_lut.py

输出:
  sin_quarter_4096x14.hex    — Quartus/Vivado $readmemh 格式
  sin_quarter_4096x14.coe    — Vivado Block Memory Generator 格式
  sin_quarter_4096x14.mif    — Quartus ROM IP 格式

参数:
  POINTS = 4096   (12-bit 地址)
  WIDTH  = 14     (14-bit 有符号数据)
  Vmax   = 8191   (2^13 - 1, 正弦峰值)
"""

import math

POINTS = 4096      # 地址深度
WIDTH  = 14        # 数据位宽
VMAX   = 8191      # 2^(14-1) - 1 = 8191, 有符号正峰值

def generate():
    """生成 quarter-wave (0 ~ π/2) 正弦表"""
    values = []
    for i in range(POINTS):
        # 0 到 π/2 对应 i = 0 到 POINTS-1
        phase = (math.pi / 2.0) * i / (POINTS - 1)
        val = int(VMAX * math.sin(phase) + 0.5)
        val = max(0, min(VMAX, val))  # 钳位
        values.append(val)
    return values


def write_hex(filename, values):
    """写入 Intel HEX 风格文本文件 (每行一个值)"""
    with open(filename, 'w') as f:
        for v in values:
            f.write(f"{v:04X}\n")
    print(f"Generated: {filename} ({len(values)} entries)")


def write_coe(filename, values):
    """写入 Vivado .coe 格式"""
    with open(filename, 'w') as f:
        f.write(f"; Sine wave quarter-wave LUT\n")
        f.write(f"; {POINTS} points × {WIDTH} bits\n")
        f.write(f"memory_initialization_radix=16;\n")
        f.write(f"memory_initialization_vector=\n")
        for i, v in enumerate(values):
            if i < len(values) - 1:
                f.write(f"{v:04X},\n")
            else:
                f.write(f"{v:04X};\n")
    print(f"Generated: {filename}")


def write_mif(filename, values):
    """写入 Quartus .mif 格式"""
    with open(filename, 'w') as f:
        addr_bits = int(math.log2(POINTS))
        f.write(f"-- Sine wave quarter-wave LUT\n")
        f.write(f"-- {POINTS} points × {WIDTH} bits\n\n")
        f.write(f"WIDTH={WIDTH};\n")
        f.write(f"DEPTH={POINTS};\n")
        f.write(f"ADDRESS_RADIX=HEX;\n")
        f.write(f"DATA_RADIX=HEX;\n\n")
        f.write(f"CONTENT BEGIN\n")
        for i, v in enumerate(values):
            if i % 8 == 0:
                pass  # 每 8 个换行
            f.write(f"  {i:03X} : {v:04X};\n")
        f.write(f"END;\n")
    print(f"Generated: {filename}")


def main():
    values = generate()

    # 验证
    print(f"Sine LUT Generator")
    print(f"  Points : {POINTS}")
    print(f"  Width  : {WIDTH} bits")
    print(f"  Vmax   : {VMAX}")
    print(f"  First  : {values[0]}")
    print(f"  Mid    : {values[POINTS//2]} (should be ~{int(VMAX*math.sin(math.pi/4))})")
    print(f"  Last   : {values[-1]} (should be {VMAX})")
    print()

    write_hex("sin_quarter_4096x14.hex", values)
    write_coe("sin_quarter_4096x14.coe", values)
    write_mif("sin_quarter_4096x14.mif", values)

    print("\nVerilog usage:")
    print("  // In simple_sin_lut.v:")
    print("  initial $readmemh(\"sin_quarter_4096x14.hex\", lut_mem);")
    print()
    print("Vivado usage:")
    print("  Block Memory Generator → ROM → Load sin_quarter_4096x14.coe")
    print()
    print("Quartus usage:")
    print("  ROM: 1-PORT → Load sin_quarter_4096x14.mif")


if __name__ == "__main__":
    main()
