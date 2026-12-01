# lighting OS CH32V003 管理固件

CH32V003F4U6 负责按键、电源状态、AXP2101 轮询、关机 LED 电量和 ESP32-S3 的 ROM 下载救援控制。

## 构建依赖（均不在仓库内）

- `ch32v003fun`（MIT）：`https://github.com/cnlohr/ch32v003fun`，通过 `CH32FUN` 指定 `ch32fun` 目录。
- RISC-V GCC（`-march=rv32ec -mabi=ilp32e`）。本次构建验证使用 ESP-IDF 自带的
  `riscv32-esp-elf-gcc 14.2.0` 加 ch32v003fun 提供的预编译 `libgcc.a`，未使用 xPack
  15.2.0；两者生成的架构均为 rv32ec，但独立工具链构建仍需复验。
- `GNU make`（ezwinports 4.4.1）。
- `minichlink`（随 ch32v003fun 提供）用于烧录，未在本任务中使用。

```powershell
make PREFIX=riscv32-esp-elf CH32FUN=C:/path/to/ch32v003fun/ch32fun
py -3 -m unittest discover -s tests -v
```

## 已核实依据

- 引脚来自 `硬件/设计文件/PCB数据/网络表_2026-11-20.enet`。
- AXP2101 寄存器依据本地 Datasheet 6.13.2：REG 0x00 bit5 VBUS good、REG 0x01 bit[6:5] 电流方向、REG 0x18 bit3 电量计使能、REG 0xA4 电量百分比；TWSI 地址 0x68/0x69（7 位 0x34）。
- 帧格式与 ESP32-S3 固件一致：SOF `0xA5`、版本 1、64 字节上限、CRC16。

## 未验证 / 未完成

- 全部电气行为未上板验证：按键极性、EN/BOOT 经 Q3/Q4 的实际电平、WS2812 5V 供电下的数据电平与时序、PMIC 总线时序、马达驱动。
- I²C 从机已实现中断驱动的轮询骨架（地址假定 `0x2A`，默认 PC1/PC2 映射），但默认引脚映射、`STOPF` 清除方式、与 ESP32-S3 的实际互通均未验证。ESP 侧尚未实现对应客户端。
- USB 插入仅通过轮询 AXP2101 判断，因为网表未把 VBUS 或 PMIC 中断接到 CH32。
- 低电量禁止开机阈值、睡眠唤醒策略、马达触觉反馈未实现，等待实测与需求确认。
- `tests/test_logic.py` 是主机等价模型测试，不是编译后固件二进制的测试。

## 许可证

AGPL-3.0-or-later。
