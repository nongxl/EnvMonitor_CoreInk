#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
CoreInk Humidor & Environmental Monitor - M5Burner Firmware Packaging Script
打包 M5Stack CoreInk 固件为 M5Burner 发布规范包及 0x0 合并镜像。
"""

import os
import sys
import shutil
import json
import zipfile
import subprocess
import argparse
from pathlib import Path

# 确保在 Windows 控制台下支持 UTF-8 打印输出，防止 GBK 编码崩溃
if sys.platform.startswith("win"):
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
        sys.stderr.reconfigure(encoding="utf-8", errors="replace")
    except Exception:
        pass

PROJECT_ROOT = Path(__file__).resolve().parent.parent
PIO_BUILD_DIR = PROJECT_ROOT / ".pio" / "build" / "m5stack-coreink"
DIST_DIR = PROJECT_ROOT / "dist"

# ESP32 4MB Flash 分区烧录地址布局
FLASH_LAYOUT = [
    ("bootloader", 0x1000, "bootloader.bin"),
    ("partitions", 0x8000, "partitions.bin"),
    ("boot_app0",  0xe000, "boot_app0.bin"),
    ("firmware",   0x10000, "firmware.bin"),
]

# 标准 OTA boot_app0 (8192 字节) 数据模板 (如果系统中未安装 platformio sdk 时备用)
BOOT_APP0_HEX_HEADER = bytes.fromhex(
    "01000000ffffffffffffffffffffffffffffffffffffffffffffffffffffffff9a984347"
)

RELEASE_INFO_CN = """【固件名称】
CoreInk Humidor & Environmental Monitor (雪茄箱 / 室内环境监测仪)

【必须外接硬件 / 传感器说明】
⚠️ 运行本固件必须连接以下传感器，否则无法完成环境感知：
• 主控设备：M5Stack CoreInk (ESP32-PICO-D4，1.54 寸 E-Ink 电子墨水屏)
• 必须传感器：M5Stack Unit ENV-Pro (内置 Bosch BME688 传感器，SKU: U170)
• 连接方式：通过 Grove HY2.0-4P 线缆直接插入 CoreInk 机身顶部的 Port A (I2C 端口：SDA=G32, SCL=G33)

【主要特性】
1. 墨水屏全正相白底黑字显示，护眼纸质质感，强光清晰，双批次屏幕 (D67/M09) 动态驱动防冻结。
2. 室内与雪茄养护全维监测：高精度温湿度(0.1分辨率/65%黄金参考线)、气压、换算海拔高度、Bosch BSEC 空气质量(IAQ/Static IAQ/bVOC/eCO2)及气敏电阻原生阻值。
3. 双曲线历史趋势折线图：支持 10m / 1h / 6h / 24h / 2d / 7d 滚轮自由缩放与历史平移回溯。
4. 四档智能功耗架构：Realtime (高频监测 ~10h)、Balanced (日常浅睡 ~6天)、Eco ULP (1小时周期深睡 ~2个月)、On-Demand (按需唤醒测量 ~4个月+)。
5. 开机可选 Wi-Fi NTP 校时至硬件 RTC，对时完毕彻底断开 Wi-Fi 射频，纯离线零辐射超长续航。

【按键操作】
• G5 (EXT 按键)：短按在【主仪表盘】与【空气质量实验室】之间切换；长按(>=800ms)呼出【功耗模式选单】。
• 顶部三向拨轮：G37(上推放大/向后回溯)、G39(下拉缩小/向前平移)、G38(中键短按切换缩放/平移模式)。
• 电源键 (G27)：单击重启；双击彻底关机断电。
"""

RELEASE_INFO_EN = """[Firmware Name]
CoreInk Humidor & Environmental Monitor (Cigar Humidor & Air Quality Monitor)

[Required Sensor & Hardware Notice]
⚠️ This firmware REQUIRES external sensor hardware to function properly:
• Main Device: M5Stack CoreInk (ESP32-PICO-D4 with 1.54" E-Ink Display)
• Required Sensor: M5Stack Unit ENV-Pro (equipped with Bosch BME688, SKU: U170)
• Connection: Plug into CoreInk Port A (Grove HY2.0-4P connector on the top, I2C: SDA=GPIO32, SCL=GPIO33)

[Key Features]
1. Crisp True Positive E-Ink Display: Paper-like readability in direct sunlight. Universal auto-probe driver supports both D67 and M09 hardware batches without freezing or flashing.
2. Comprehensive Environmental Sensing: High-precision Temp & Humidity (0.1 resolution with 65% RH humidor benchmark), Atmospheric Pressure, Altitude, and Bosch BSEC Air Quality Engine (IAQ, Static IAQ, bVOC, eCO2, raw gas resistance).
3. Dynamic Dual-Curve History Charts: Smooth zoom (5m to 7d) and bidirectional time-travel panning using the dial switch.
4. 4 Intelligent Power Modes: Realtime (~10h), Balanced (~6 days with dynamic light-sleep), Eco ULP (~2 months with 1-hour deep-sleep cycle), and On-Demand (~4+ months).
5. Fast Wi-Fi NTP Time Sync: Syncs RTC (BM8563) on boot and shuts off Wi-Fi immediately for ultra-low power offline operation.

[Controls]
• G5 (EXT Button): Short press to toggle Main Dashboard / Air Quality Lab; Long press (>=800ms) to open Power Mode Menu.
• Top Dial Wheel: G37 (Up / Zoom-in / Pan-back), G39 (Down / Zoom-out / Pan-forward), G38 (Mid-click to toggle Zoom/Pan mode).
• Power Button (G27): Click to reboot; Double-click to power off completely.
"""


def find_boot_app0():
    """在 PlatformIO packages 或本地查找 boot_app0.bin"""
    user_home = Path.home()
    search_paths = [
        user_home / ".platformio" / "packages" / "framework-arduinoespressif32" / "tools" / "partitions" / "boot_app0.bin",
        PROJECT_ROOT / ".pio" / "build" / "m5stack-coreink" / "boot_app0.bin"
    ]
    for p in search_paths:
        if p.exists() and p.stat().st_size == 8192:
            return p

    # 通配查找
    packages_dir = user_home / ".platformio" / "packages"
    if packages_dir.exists():
        for found in packages_dir.glob("**/tools/partitions/boot_app0.bin"):
            if found.is_file() and found.stat().st_size == 8192:
                return found

    return None


def generate_fallback_boot_app0(dest_path: Path):
    """如果找不到 boot_app0.bin，生成标准 8192 字节的 boot_app0 文件"""
    content = bytearray(b'\xff' * 8192)
    content[0:len(BOOT_APP0_HEX_HEADER)] = BOOT_APP0_HEX_HEADER
    dest_path.write_bytes(content)
    return dest_path


def find_esptool():
    """查找系统中可用的 esptool"""
    user_home = Path.home()
    candidates = [
        user_home / ".platformio" / "penv" / "Scripts" / "esptool.exe",
        user_home / ".platformio" / "penv" / "bin" / "esptool",
    ]
    for c in candidates:
        if c.exists():
            return str(c)

    # 尝试 PATH
    which_esptool = shutil.which("esptool.py") or shutil.which("esptool")
    if which_esptool:
        return which_esptool

    return None


def create_merged_bin_python(parts, output_path: Path, flash_size_mb: int = 4):
    """
    纯 Python 备用实现：根据地址布局将各个 bin 拼接填充为一个完整的 0x0 固件文件
    """
    max_addr = flash_size_mb * 1024 * 1024
    merged_data = bytearray(b'\xff' * max_addr)

    actual_end = 0
    for offset, file_path in parts:
        data = Path(file_path).read_bytes()
        end_offset = offset + len(data)
        if end_offset > max_addr:
            raise ValueError(f"File {file_path} exceeds maximum flash size {flash_size_mb}MB")
        merged_data[offset:end_offset] = data
        if end_offset > actual_end:
            actual_end = end_offset

    # 裁剪到 64KB 对齐以减小体积，方便烧录
    align_size = ((actual_end + 0xFFFF) // 0x10000) * 0x10000
    output_path.write_bytes(merged_data[:align_size])
    print(f"[OK] Pure-Python merged 0x0 binary generated: {output_path} ({align_size / 1024:.1f} KB)")


def create_merged_bin_esptool(esptool_cmd, parts, output_path: Path):
    """
    使用官方 esptool 生成标准合并固件
    """
    cmd = [
        esptool_cmd,
        "--chip", "esp32",
        "merge_bin",
        "-o", str(output_path),
        "--flash_mode", "dio",
        "--flash_freq", "40m",
        "--flash_size", "4MB",
    ]
    for offset, file_path in parts:
        cmd.extend([hex(offset), str(file_path)])

    # esptool 5.x 支持 merge-bin
    result = subprocess.run(cmd, capture_output=True, text=True)
    if result.returncode != 0:
        # 尝试将 merge_bin 替换为 merge-bin
        cmd[cmd.index("merge_bin")] = "merge-bin"
        result = subprocess.run(cmd, capture_output=True, text=True)

    if result.returncode == 0:
        print(f"[OK] esptool merged 0x0 binary generated: {output_path}")
        return True
    else:
        print(f"[WARN] esptool failed ({result.stderr.strip()}), falling back to Python merge...")
        return False


def main():
    parser = argparse.ArgumentParser(description="Package firmware for M5Burner and ESP32 flash.")
    parser.add_argument("--version", default="1.0.0", help="Firmware version (default: 1.0.0)")
    parser.add_argument("--build", action="store_true", help="Run 'pio run' before packaging")
    parser.add_argument("--clean", action="store_true", help="Clean dist folder before building")
    args = parser.parse_args()

    version = args.version.lstrip("v")
    print(f"==================================================")
    print(f" M5Stack CoreInk Humidor Monitor - Packaging Tool")
    print(f" Version: v{version}")
    print(f"==================================================")

    if args.build or not (PIO_BUILD_DIR / "firmware.bin").exists():
        print("\n[1/5] Building firmware with PlatformIO (pio run)...")
        res = subprocess.run(["pio", "run"], cwd=str(PROJECT_ROOT))
        if res.returncode != 0:
            print("[ERROR] PlatformIO build failed! Please check compile errors.")
            sys.exit(1)
    else:
        print("\n[1/5] Using existing PlatformIO build artifacts.")

    # 验证 bin 文件
    bootloader_path = PIO_BUILD_DIR / "bootloader.bin"
    partitions_path = PIO_BUILD_DIR / "partitions.bin"
    firmware_path = PIO_BUILD_DIR / "firmware.bin"

    for f in [bootloader_path, partitions_path, firmware_path]:
        if not f.exists():
            print(f"[ERROR] Required binary missing: {f}")
            print("Please run with --build or execute 'pio run' first.")
            sys.exit(1)

    # 查找或生成 boot_app0.bin
    boot_app0_src = find_boot_app0()
    DIST_DIR.mkdir(parents=True, exist_ok=True)
    tmp_boot_app0 = DIST_DIR / "boot_app0.bin"
    if boot_app0_src:
        shutil.copy2(boot_app0_src, tmp_boot_app0)
    else:
        print("[INFO] Generating standard 8KB boot_app0.bin...")
        generate_fallback_boot_app0(tmp_boot_app0)

    print("\n[2/5] Preparing M5Burner package directory layout...")
    pkg_root = DIST_DIR / "m5burner_pkg"
    if pkg_root.exists():
        shutil.rmtree(pkg_root)
    pkg_firmware = pkg_root / "firmware"
    pkg_firmware.mkdir(parents=True, exist_ok=True)

    # 复制二进制到 M5Burner 规范命名 (name_0xOFFSET.bin)
    shutil.copy2(bootloader_path, pkg_firmware / "bootloader_0x1000.bin")
    shutil.copy2(partitions_path, pkg_firmware / "partitions_0x8000.bin")
    shutil.copy2(tmp_boot_app0,   pkg_firmware / "boot_app0_0xe000.bin")
    shutil.copy2(firmware_path,   pkg_firmware / "firmware_0x10000.bin")

    # 创建 m5burner.json
    m5burner_json_data = {
        "name": "CoreInk Humidor & EnvMonitor",
        "description": "High-precision cigar humidor and environmental monitor for M5Stack CoreInk with Unit ENV-Pro (BME688). Features dual-curve zoomable history charts, Bosch BSEC IAQ/eCO2/bVOC engine, and 4 power modes.",
        "keywords": "CoreInk, ENV-Pro, BME688, Humidor, E-Ink, AirQuality, IAQ, Weather",
        "author": "Antigravity",
        "repository": "https://github.com/nongxl/EnvMonitor_CoreInk",
        "version": f"{version}",
        "framework": "Arduino",
        "firmware_category": [
            {
                "CoreInk": {
                    "path": "firmware",
                    "device": [
                        "M5Stack CoreInk"
                    ],
                    "default_baud": 921600
                }
            }
        ]
    }

    with open(pkg_root / "m5burner.json", "w", encoding="utf-8") as jf:
        json.dump(m5burner_json_data, jf, indent=2, ensure_ascii=False)

    print("\n[3/5] Creating M5Burner distribution ZIP archive...")
    zip_filename = f"EnvMonitor_CoreInk_v{version}_m5burner.zip"
    zip_path = DIST_DIR / zip_filename
    if zip_path.exists():
        zip_path.unlink()

    with zipfile.ZipFile(zip_path, "w", zipfile.ZIP_DEFLATED) as zf:
        for file in pkg_root.rglob("*"):
            if file.is_file():
                arcname = file.relative_to(pkg_root)
                zf.write(file, arcname)
    print(f"[OK] M5Burner ZIP created: {zip_path} ({zip_path.stat().st_size / 1024:.1f} KB)")

    print("\n[4/5] Creating single merged 0x0 binary (for 1-click flashing / web burner)...")
    merged_bin_name = f"EnvMonitor_CoreInk_v{version}_merged_0x0.bin"
    merged_bin_path = DIST_DIR / merged_bin_name

    parts = [
        (0x1000, bootloader_path),
        (0x8000, partitions_path),
        (0xe000, tmp_boot_app0),
        (0x10000, firmware_path),
    ]

    esptool_path = find_esptool()
    merged_success = False
    if esptool_path:
        print(f"[INFO] Found esptool at: {esptool_path}")
        merged_success = create_merged_bin_esptool(esptool_path, parts, merged_bin_path)

    if not merged_success:
        create_merged_bin_python(parts, merged_bin_path)

    print("\n[5/5] Generating Release Notes (Chinese & English)...")
    release_doc = DIST_DIR / f"RELEASE_INFO_v{version}.md"
    release_content = f"""# CoreInk Humidor & Environmental Monitor - v{version} Release Package

## 📁 打包产物说明 (Distribution Files)

| 文件名 | 用途说明 | 使用方法 |
| :--- | :--- | :--- |
| **`{zip_filename}`** | **M5Burner 官方固件安装包** | 在 M5Burner 软件中选择 Custom/导入，或者发布至 M5Burner 社区平台。 |
| **`{merged_bin_name}`** | **0x0 单一完整烧录镜像** | 适用于 esptool / Web Flash 工具，烧录起始地址填 `0x0` 即可一键刷入。 |

---

## 🇨🇳 中文介绍与发布文案 (Chinese Description)

{RELEASE_INFO_CN}

---

## 🇬🇧 英文介绍与发布文案 (English Description)

{RELEASE_INFO_EN}
"""
    release_doc.write_text(release_content, encoding="utf-8")
    print(f"[OK] Release notes saved: {release_doc}")

    # 清理临时文件
    if tmp_boot_app0.exists():
        tmp_boot_app0.unlink()
    if pkg_root.exists():
        shutil.rmtree(pkg_root)

    print("\n==================================================")
    print(f"[SUCCESS] 打包完成！生成的文件位于项目 dist 目录下：")
    print(f" 1. M5Burner 专版 ZIP : {zip_path}")
    print(f" 2. 0x0 合并固件 BIN : {merged_bin_path}")
    print(f" 3. 中英文发布说明文档: {release_doc}")
    print("==================================================")


if __name__ == "__main__":
    main()
