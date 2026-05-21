# STM32F407VET6 Key OLED 工程

这是一个面向 STM32F407VET6 的 CMake + Arm GNU Toolchain 工程，包含按键输入、SSD1306 OLED 显示和菜单 UI 相关代码。工程不依赖 CubeMX 生成流程，CMSIS 与 STM32F4 HAL 驱动已经随仓库放在 `Drivers/` 目录中。

## 环境要求

需要安装以下工具：

- Arm GNU Toolchain：提供 `arm-none-eabi-gcc`、`arm-none-eabi-objcopy`、`arm-none-eabi-size`
- CMake 3.20 或更新版本
- Ninja
- 可选：OpenOCD，用于 SWD 烧录和调试
- 可选：VS Code 扩展 `C/C++`、`CMake Tools`、`Cortex-Debug`

macOS 可以使用 Homebrew：

```sh
brew install --cask gcc-arm-embedded
brew install cmake ninja openocd
```

Linux 可以使用发行版包管理器安装 `cmake`、`ninja-build`、`openocd`，Arm GNU Toolchain 建议使用 Arm 官方压缩包或发行版软件源提供的 `gcc-arm-none-eabi`。

Windows 建议安装 Arm GNU Toolchain、CMake、Ninja 和 OpenOCD，并把它们的 `bin` 目录加入 `PATH`。如果不想修改全局 `PATH`，可以设置环境变量 `ARM_NONE_EABI_ROOT` 指向 Arm 工具链安装根目录，例如 `C:\Program Files (x86)\Arm GNU Toolchain arm-none-eabi\...`。

## 命令行构建

调试构建：

```sh
cmake --preset debug
cmake --build --preset debug
```

发布构建：

```sh
cmake --preset release
cmake --build --preset release
```

可用配置预设：

- `debug`：调试构建，`-Og -g3`
- `release`：发布构建，`-O2`
- `relwithdebinfo`：发布优化并保留调试信息
- `minsizerel`：体积优先，`-Os`

调试构建产物位于 `build/debug/`：

- `key_oled.elf`
- `key_oled.hex`
- `key_oled.bin`
- `key_oled.map`

## VS Code 使用方式

直接用 VS Code 打开工程根目录。工程已配置 CMake Presets，C/C++ IntelliSense 由 CMake Tools 提供，头文件路径、宏定义和编译参数会跟随当前 CMake 配置。

常用入口：

- 命令面板：`CMake: Select Configure Preset` 选择 `debug` 或 `release`
- 命令面板：`CMake: Build`
- 任务面板：运行 `Build: Debug`、`Build: Release`、`Flash`、`Probe`
- 运行和调试面板：选择 `Debug STM32F407VET6`

首次打开后，如果 IntelliSense 没有立刻生效，先执行一次：

```sh
cmake --preset debug
```

## SWD 烧录

默认烧录器配置为 CMSIS-DAP：

```sh
cmake --build --preset flash
```

烧录前检查连接：

```sh
cmake --build --preset probe
```

其他 OpenOCD 目标：

- `probe`：只连接目标并打印 OpenOCD target 信息
- `flash`：构建后复位、暂停、烧录 ELF、校验并复位运行
- `flash-fast`：构建后直接 halt、烧录、校验并复位运行
- `flash-reset-halt`：烧录后保持 halt，便于恢复或调试
- `erase`：整片擦除
- `unlock`：解除 RDP Level 1 读保护，会整片擦除；RDP Level 2 不可恢复

如果使用 ST-Link：

```sh
cmake --preset debug -DOPENOCD_INTERFACE=interface/stlink.cfg
cmake --build --preset flash
```

如果连线较长或连接不稳定，可以降低 SWD 速度：

```sh
cmake --preset debug -DOPENOCD_ADAPTER_SPEED=500
cmake --build --preset probe
```

## UART Bootloader 烧录

当 SWD 无法连接时，可以使用 STM32 出厂 UART Bootloader 和网页烧录工具：

1. USB-UART 的 TX 接 MCU RX，RX 接 MCU TX，GND 接 GND。
2. 拉高 `BOOT0`，复位或重新上电。
3. 在工程根目录启动静态服务器：

```sh
python3 -m http.server 8765
```

然后用 Chrome 或 Edge 打开：

```text
http://localhost:8765/uart_flasher_web/stm32-uart-flasher.html
```

页面中选择串口和 `build/debug/key_oled.bin`，默认烧录地址 `0x08000000` 适用于 STM32F4 正常 Flash 启动。

## 目录结构

```text
Core/Inc/      用户头文件和 HAL 配置
Core/Src/      用户源码、初始化代码和中断处理
Drivers/       随工程保存的 CMSIS 和 STM32F4 HAL 驱动
Startup/       GCC 启动汇编
LDScripts/     STM32F407VETx Flash 链接脚本
cmake/         Arm GCC 交叉编译工具链文件
.vscode/       VS Code 构建、调试和 IntelliSense 配置
uart_flasher_web/  浏览器 UART Bootloader 烧录工具
```

## 关键配置

- MCU 宏：`STM32F407xx`
- HAL 宏：`USE_HAL_DRIVER`
- CPU：Cortex-M4F，硬件浮点 `fpv4-sp-d16`
- Flash：512 KB
- RAM：128 KB SRAM + 64 KB CCM RAM
- 默认链接脚本：`LDScripts/STM32F407VETx_FLASH.ld`
- 默认 OpenOCD target：`target/stm32f4x.cfg`

## 修改工程目标名

工程默认输出名是 `key_oled`。如果只是临时修改本次构建的输出名，可以在配置时传入 `FIRMWARE_TARGET`：

```sh
cmake --preset debug -DFIRMWARE_TARGET=your_name
cmake --build --preset debug
```

生成的文件会变成：

```text
build/debug/your_name.elf
build/debug/your_name.hex
build/debug/your_name.bin
```

如果要永久修改，编辑 `CMakePresets.json` 中的默认值：

```json
"FIRMWARE_TARGET": "key_oled"
```

例如改成：

```json
"FIRMWARE_TARGET": "stm32_menu"
```

然后重新配置并构建：

```sh
cmake --preset debug
cmake --build --preset debug
```

如果使用 VS Code 的 Cortex-Debug，还需要同步修改 `.vscode/launch.json` 里的 ELF 路径：

```json
"executable": "${workspaceFolder}/build/debug/stm32_menu.elf"
```
