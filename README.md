# STM32F103 USB MIDI 控制器

## 项目简介

这是一个基于 STM32F103C8T6 的 USB MIDI 设备，支持通过串口接收外部控制信号（如 RT1052 触摸屏）并转换为 MIDI 信号发送给 DAW 软件。

### 主要功能
- **USB MIDI 设备**: 即插即用，兼容 Windows/macOS/Linux
- **串口控制**: 通过 USART2 接收外部触摸屏或控制器的指令
- **钢琴键盘支持**: 支持 7 个八度（84键）的虚拟钢琴
- **状态指示**: LED 指示 USB 连接状态
- **实时响应**: 中断驱动的串口接收，低延迟 MIDI 输出

## 硬件要求

- **开发板**: STM32F103C8T6 (Blue Pill)
- **USB 线**: Micro USB 数据线
- **RT1052 开发板** (可选，用于触摸屏控制): NXP RT1052 带 5寸触摸屏

## 硬件连接

### STM32 USB 连接
```
STM32F103C8T6
├── PA11 (USB_DM) → USB D-
├── PA12 (USB_DP) → USB D+
├── GND           → USB GND
└── 5V            → USB VCC

注意: Blue Pill 需要 1.5k 电阻上拉 D+ 到 3.3V
```

### RT1052 串口连接
```
RT1052                    STM32F103
├── TX (UART1)    →       PA3 (USART2_RX)
├── GND           →       GND
└── 3.3V          →       3.3V (可选，共地即可)

波特率: 115200, 8N1
```

### LED 状态指示
- **PC13** (板载 LED): USB 连接状态
  - 常亮 = USB 已连接，工作正常
  - 闪烁 = USB 未连接
  - 熄灭 = 初始化失败

## 快速开始

### 1. 编译下载
```bash
# 使用 Keil MDK
open MDK-ARM/midi1.uvprojx
# 或 STM32CubeIDE
open .  # 作为现有项目导入
```

编译后通过 ST-Link 或串口下载到 STM32。

### 2. USB 连接测试
1. 用 USB 线连接 STM32 到电脑
2. 等待 Windows 自动安装驱动
3. 打开设备管理器 → 声音设备，确认看到 "USB Audio Device"
4. 打开 DAW 软件，选择 "USB Audio Device" 作为 MIDI 输入
5. STM32 启动时会自动播放 C-E-G 和弦测试音

### 3. 串口测试（无需 RT1052）
使用 USB 转 TTL 模块连接 STM32 的 PA3，通过串口助手发送十六进制数据：

```
发送: 90 3C 64 58  → 播放 C4 (中央C)
发送: 80 3C 00 BC  → 停止 C4
```

详见 [TEST_GUIDE.md](TEST_GUIDE.md)

### 4. 连接 RT1052 触摸屏
1. 按上述连接 RT1052 的 TX 到 STM32 的 PA3
2. 在 RT1052 上运行钢琴键盘程序
3. 按下触摸屏琴键，DAW 中应听到对应音符

详见 [RT1052_PROTOCOL.md](RT1052_PROTOCOL.md)

## 项目结构

```
.
├── Core/
│   └── Src/
│       └── main.c              # 主程序，串口接收和 MIDI 处理
├── USB_DEVICE/
│   └── App/
│       ├── usbd_audio_if.c     # USB MIDI 接口
│       └── usbd_desc.c         # USB 描述符
├── Middlewares/
│   └── ST/STM32_USB_Device_Library/
│       └── Class/AUDIO/
│           └── Src/usbd_audio.c # USB MIDI 类实现
├── README.md                   # 本文件
├── README_MIDI.md              # USB MIDI 详细说明
├── RT1052_PROTOCOL.md          # RT1052 通信协议
└── TEST_GUIDE.md               # 测试指南
```

## 通信协议

### UART 数据格式
波特率: 115200, 8位数据, 1位停止, 无校验

### MIDI 消息帧 (4字节)
```
[命令] [音符] [力度] [校验和]
```

| 字节 | 名称 | 范围 | 说明 |
|------|------|------|------|
| 0 | 命令 | 0x80/0x90 | 0x80=Note Off, 0x90=Note On |
| 1 | 音符 | 0-127 | MIDI 音符编号 |
| 2 | 力度 | 0-127 | 按键力度 |
| 3 | 校验 | - | 命令 ^ 音符 ^ 力度 |

### 示例
```c
// 发送 C4 Note On (力度 100)
uint8_t msg[4] = {0x90, 0x3C, 0x64, 0x58};  // 0x90 ^ 0x3C ^ 0x64 = 0x58
UART_Send(msg, 4);

// 发送 C4 Note Off
uint8_t msg[4] = {0x80, 0x3C, 0x00, 0xBC};  // 0x80 ^ 0x3C ^ 0x00 = 0xBC
UART_Send(msg, 4);
```

### 音符编号表

| 八度 | C | D | E | F | G | A | B |
|------|---|---|---|---|---|---|---|
| 1 | 24| 26| 28| 29| 31| 33| 35|
| 2 | 36| 38| 40| 41| 43| 45| 47|
| 3 | 48| 50| 52| 53| 55| 57| 59|
| 4 | 60| 62| 64| 65| 67| 69| 71|
| 5 | 72| 74| 76| 77| 79| 81| 83|
| 6 | 84| 86| 88| 89| 91| 93| 95|
| 7 | 96| 98|100|101|103|105|107|

黑键 (+1, +3, +6, +8, +10):
- C# = C + 1, D# = D + 3, F# = F + 6, G# = G + 8, A# = A + 10

## 功能特性

### 当前实现
- ✅ USB MIDI 设备枚举
- ✅ 串口中断接收
- ✅ Note On/Off 消息处理
- ✅ 4字节协议解析（带校验）
- ✅ USB 状态指示（LED）
- ✅ 防重复按键保护
- ✅ 7个八度音符支持（24-107）

### 可扩展功能
- [ ] 弯音轮 (Pitch Bend)
- [ ] 调制轮 (Modulation)
- [ ] 延音踏板 (Sustain)
- [ ] 八度切换按钮
- [ ] 音量控制
- [ ] 音色切换 (Program Change)

## 故障排除

| 问题 | 检查项 | 解决方案 |
|------|--------|----------|
| USB 不识别 | 1.5k 上拉电阻 | 焊接 D+ 到 3.3V 的 1.5k 电阻 |
| MIDI 无声音 | DAW 设置 | 检查 MIDI 输入设备选择 |
| 串口无响应 | 波特率 | 确认设置为 115200 |
| 音符错乱 | 校验和 | 重新计算校验和 |
| 音符卡住 | Note Off | 确保发送了对应的 Note Off |

详见 [TEST_GUIDE.md](TEST_GUIDE.md) 的故障排除章节。

## 开发指南

### 添加新的 MIDI 控制器

在 `main.c` 中添加控制器处理：

```c
// 发送控制变更 (CC) 消息
void MIDI_SendControlChange(uint8_t channel, uint8_t controller, uint8_t value)
{
    USB_MIDI_EventPacket_t packet;
    packet.cin = 0x0B;
    packet.midi[0] = 0xB0 | (channel & 0x0F);
    packet.midi[1] = controller;
    packet.midi[2] = value;
    USBD_MIDI_SendData(&hUsbDeviceFS, (uint8_t*)&packet, sizeof(packet));
}
```

### 修改串口协议

当前协议使用 4 字节固定格式。如需修改，编辑 `ProcessReceivedByte()` 函数：

```c
void ProcessReceivedByte(uint8_t byte)
{
    // 自定义状态机实现
    switch (midi_parse_state) {
        // ...
    }
}
```

## 性能参数

- **USB MIDI 延迟**: < 1ms
- **串口接收延迟**: < 0.1ms (中断驱动)
- **最大同时音符**: 128 (受限于 MIDI 协议)
- **推荐采样率**: 触摸屏 100Hz 以上

## 参考文档

- [USB MIDI 规范](https://www.usb.org/sites/default/files/midi10.pdf)
- [MIDI 消息格式](https://www.midi.org/specifications)
- [STM32 USB 设备库文档](https://www.st.com)

## 文件说明

| 文件 | 说明 |
|------|------|
| [README.md](README.md) | 项目总览 (本文件) |
| [README_MIDI.md](README_MIDI.md) | USB MIDI 技术细节 |
| [RT1052_PROTOCOL.md](RT1052_PROTOCOL.md) | RT1052 通信协议和参考代码 |
| [TEST_GUIDE.md](TEST_GUIDE.md) | 测试指南和故障排除 |

## 作者

修改: Claude Code Assistant
日期: 2026-03-16

## 许可证

本项目基于 STMicroelectronics 的 HAL 库和 USB 设备库开发，遵循原始许可证条款。
