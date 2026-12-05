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
make test    # Python 模型测试 + 主机 C 单元测试
make check   # 交叉构建 + Flash/RAM 预算断言
```

`make test` 需要主机 C 编译器（`HOST_CC`，默认 `gcc`）和 Python（`PYTHON`）。

## 烧录

CH32V003 **只能经 SWIO（PD1）单线调试口烧录**，没有 UART ISP；必须使用 WCH-LinkE
（或兼容 SWIO 调试器），普通 CH340 串口不能烧录。连接 WCH-LinkE 后：

```powershell
make info    # 读取芯片信息
make flash   # 写入 lighting_ch32.bin 并复位运行
make recover # 全片擦除，用于恢复
```

如未检测到调试器，`make info` 会失败；请确认 WCH-LinkE 已插好、SWIO/GND/3V3 接线正确。

## 已核实依据

- 引脚来自 `硬件/设计文件/PCB数据/网络表_2026-11-20.enet`。
- AXP2101 寄存器依据本地 Datasheet 6.13.2：REG 0x00 bit5 VBUS good、REG 0x01 bit[6:5] 电流方向、REG 0x18 bit3 电量计使能、REG 0xA4 电量百分比；TWSI 地址 0x68/0x69（7 位 0x34）。
- 帧格式与 ESP32-S3 固件一致：SOF `0xA5`、版本 1、64 字节上限、CRC16。

## 未验证 / 未完成

- 全部电气行为未上板验证：按键极性、EN/BOOT 经 Q3/Q4 的实际电平、WS2812 5V 供电下的数据电平与时序、PMIC 总线时序、马达驱动。
- I²C 从机已实现中断驱动收发与双缓冲（地址假定 `0x2A`，默认 PC1/PC2 映射）；控制服务
  实现 `GET_POWER` 只读响应、重复请求按“序号+命令+载荷”指纹重放、同序号不同内容拒绝，
  以及远程电源/按键/USB 命令拒绝。STOPF/错误标志清除方式、与 ESP32-S3 的实际互通仍未验证。
- USB 插入仅通过轮询 AXP2101 判断，因为网表未把 VBUS 或 PMIC 中断接到 CH32。
- ESP32 的 3V3 来自 AXP2101 **DCDC1**（REG 0x82 电压、REG 0x80 bit0 使能）。开机时按
  Datasheet 设为 3.3V 并打开；**关机只拉高 ESP_EN，不关闭 DCDC1**，因为板上
  Kpower/K1–K4 的上拉和 WS2812 供电都来自同一条 3V3。实际输出与关机功耗未测量。
- **K1–K4 在 3V3 掉电时不可用**；本轮固件刻意保持 3V3 常开以规避该问题，但代价是关机
  时整条 3V3 域持续供电，功耗未知。
- **KEY4 使用 PD7/NRST 复用脚**：需要 option byte 关闭 NRST 后才能作为 GPIO，仓库内
  `make flash` 未设置该 option byte；烧录后须用 minichlink 读取确认。
- **AXP2101 PWRON 未接任何按键**（网表仅有 PMIC 引脚），电池-only 且 PMIC 完全断电时
  无法靠按键唤醒，只能插入 USB。
- 共享总线 B 的上拉来自电池经二极管的约 3.8–3.9V 节点，高于 ESP32-S3 的 3.3V IO 耐压，
  存在反灌风险，需实测。
- I2C1 默认映射已对照 Datasheet 确认为 PC1=SDA、PC2=SCL，与网表一致；PC4/PC5 不是
  I2C 复用脚，PMIC 使用软件 I2C。
- AXP2101 看门狗（REG 0x18 bit0）默认关闭、电量计默认开启，固件未启用看门狗。
- 低电量禁止开机阈值、睡眠唤醒策略、马达触觉反馈未实现，等待实测与需求确认。
- 主机测试分两层：`tests/*.py` 是逻辑等价模型；`tests/host/test_ch32_logic.c` 直接编译
  真实 C 源码（frame/keys/power_fsm/battery_led/pmic/control_service）并 mock I²C。
  两者都不是编译后固件在硬件上的测试。

## 许可证

AGPL-3.0-or-later。
