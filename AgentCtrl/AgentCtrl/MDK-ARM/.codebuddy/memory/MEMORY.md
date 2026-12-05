# 项目长期记忆

## AgentCtrl 项目（STM32F405 + FreeRTOS，Keil MDK）
- 目录结构：项目根 = `d:\VsCodeProject\AgentSystem\AgentCtrl\AgentCtrl\`；IDE 工作区打开的是其下 `MDK-ARM` 子目录（.uvprojx 所在处）。业务代码在根下的 `H_APP` / `H_BSP` / `H_DRV` / `H_MID`，CubeMX 生成 `Core`，HAL 在 `Drivers`，FreeRTOS 在 `Middlewares`。
- 工具链：ARM Compiler 5.06（`D:\Keil_v5\ARM\ARMCC\bin\armcc.exe`），宏 `USE_HAL_DRIVER,STM32F405xx`，C99，O3，Cortex-M4.fp。
- 构建系统会生成 `MDK-ARM\build\AgentCtrl\compile_commands.json`（含 armcc 专属参数，clangd 不能直接消化）。
- clangd 实时分析配置位于项目根 `.clangd`（2026-09-14 创建）：-I 路径、-D 宏、`-isystemD:/Keil_v5/ARM/ARMCC/include`（AC5 头文件兼容 clang）。若 Keil 工程改了 IncludePath/Define 或新增源文件目录，需同步更新 `.clangd`。**配置必须放在源码目录的公共上级，不能放 MDK-ARM 子目录**（clangd 从源码文件向上查找配置）。
- `H_DRV_ESP8266.c` 存在于磁盘但未加入 Keil 编译目标。
- 用户以简体中文交流。

## 工具链坑与调试通道（2026-09-17 验证）
- **Keil 命令行 `UV4.exe -f` 烧录不可靠**：UV4 命令行编译/下载是异步的，紧跟其后的 `fromelf`/烧录会拿到旧 axf，表现为"改了代码但现象不变"。可靠烧录流程：
  1. `UV4.exe -b <proj>.uvprojx -j0 -o build_log.txt`（等 axf 时间戳更新后再继续）
  2. `D:\Keil_v5\ARM\ARMCC\bin\fromelf.exe --bin --output app.bin MDK-ARM\AgentCtrl\AgentCtrl.axf`
  3. `ST-LINK_CLI.exe -c SWD -P app.bin 0x08000000 -V -Rst -Run`（路径：`C:\Program Files (x86)\STMicroelectronics\STM32 ST-LINK Utility\ST-LINK Utility\`）
- 下载/复位后程序偶发卡在 "Agent OK"（不进入任务循环），再复位一次即恢复；属既有现象，非代码问题。
- 调试串口：COM18（CH343 USB-TTL）接 UART1，115200 8N1；`Debug()` 经 `H_BSP_UART1_Block_Transmit` 输出到 UART1（该口同时接屏幕）。辅助脚本：`.codebuddy/read_com.ps1`、`.codebuddy/log_com.ps1`。

## VOC 传感器（精讯畅通 MEMS 数字 VOC，JED101-001）
- 挂 I2C2（PB10=SCL/PB11=SDA，20kHz），7 位地址 0x2A → 写 0x54 / 读 0x55；官方手册《MEMS数字设计指南》定义：`0xA1` 读气体浓度（高字节在前）、`0x32` 写校零、上电预热约 30 秒。
- 手册示例代码里出现的 `0xE1` 并非"模拟量寄存器"（手册无此定义），仅 `0xA1` 是官方读浓度命令。
- 2026-09-17 实测：`0xA1` 恒 0，`0xE1` 恒 2~3；寄存器扫描得 `0x32=2120`(疑出厂零点)、`0x35=10000`(疑量程)、`0x81=0x54`(地址回显)、`0x37/0xE2/0xE3=0x5A5A`、`0xE4=0xAAAA`(测试填充)。结论：I2C 通信正常，传感器原始信号远低于零点，怀疑加热/恢复状态，待气体刺激验证。
