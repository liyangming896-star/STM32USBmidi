# STM32F103 USB MIDI 设备

## 项目说明

这是一个基于 STM32F103C8T6 的 USB MIDI 设备项目，可以通过 USB 连接到电脑，被识别为标准 MIDI 设备，用于控制 DAW 软件（如 FL Studio、Cubase、Ableton Live 等）。

## 硬件要求

- **开发板**: STM32F103C8T6 (Blue Pill)
- **USB 线**: Micro USB 数据线
- **注意**: Blue Pill 板可能需要焊接 1.5k 电阻上拉到 D+，或使用其他方式让电脑识别设备

## 硬件连接

### STM32F103C8T6 (Blue Pill)
```
USB 连接:
- PA11 (USB_DM) → USB D-
- PA12 (USB_DP) → USB D+
- GND → USB GND
- 5V → USB VCC

注意: 大部分 Blue Pill 板需要焊接 1.5k 电阻上拉到 D+，或修改电路
```

## 编译和下载

### 使用 Keil MDK
1. 使用 Keil MDK 打开 `MDK-ARM/midi1.uvprojx`
2. 编译项目
3. 通过 ST-Link 或串口下载到 STM32F103
4. 用 USB 线连接电脑

### 使用 STM32CubeIDE
1. 导入项目到 STM32CubeIDE
2. 编译并下载

## 使用方法

### 1. 首次连接
1. 将 USB 线连接到电脑
2. 等待 Windows 自动安装驱动（设备会被识别为"USB Audio Device"）
3. 在设备管理器中查看是否识别成功

### 2. DAW 软件设置 (以 FL Studio 为例)
1. 打开 FL Studio
2. 菜单: Options → MIDI Settings
3. 在 Input 列表中找到 "STM32 USB MIDI" 或 "USB Audio Device"
4. 启用它并选择通道
5. 加载一个乐器插件，你会听到自动播放的 C 大调音阶

### 3. 其他 DAW 软件
- **Ableton Live**: Preferences → MIDI → Input
- **Cubase**: Studio → Studio Setup → MIDI Port Setup
- **Logic Pro**: Preferences → MIDI → Input

## MIDI 函数说明

### 发送 Note On
```c
void MIDI_SendNoteOn(uint8_t channel, uint8_t note, uint8_t velocity);

// 示例: 在通道 0 发送中央 C (60)，力度 100
MIDI_SendNoteOn(0, 60, 100);
```

### 发送 Note Off
```c
void MIDI_SendNoteOff(uint8_t channel, uint8_t note);

// 示例: 在通道 0 关闭中央 C
MIDI_SendNoteOff(0, 60);
```

### 发送 Control Change (CC)
```c
void MIDI_SendControlChange(uint8_t channel, uint8_t controller, uint8_t value);

// 示例: 发送调制轮 (Modulation Wheel) 值
MIDI_SendControlChange(0, 1, 64);  // 控制器 1 (Mod Wheel)，值 64
```

## 常用 MIDI 控制器编号

| 控制器 | 编号 | 说明 |
|--------|------|------|
| Modulation Wheel | 1 | 调制轮 |
| Breath Controller | 2 | 呼吸控制器 |
| Foot Controller | 4 | 脚踏控制器 |
| Portamento Time | 5 | 滑音时间 |
| Volume | 7 | 音量 |
| Balance | 8 | 平衡 |
| Pan | 10 | 声像 |
| Expression | 11 | 表情 |
| Sustain Pedal | 64 | 延音踏板 |

## 项目结构

```
.
├── Core/
│   └── Src/
│       └── main.c          # 主程序，包含 MIDI 测试代码
├── USB_DEVICE/
│   └── App/
│       ├── usbd_audio_if.c # USB MIDI 接口实现
│       └── usbd_desc.c     # USB 描述符
├── Middlewares/
│   └── ST/
│       └── STM32_USB_Device_Library/
│           └── Class/
│               └── AUDIO/
│                   └── Src/
│                       └── usbd_audio.c  # USB MIDI 类实现
└── README_MIDI.md
```

## 修改内容

### 1. USB 描述符修改 (usbd_audio.c)
- 实现了 USB MIDI 类描述符 (bDeviceClass=0x01, bSubClass=0x03)
- 添加 Bulk IN 端点 (EP 0x81) 用于发送 MIDI 数据到 PC
- 添加 Bulk OUT 端点 (EP 0x01) 用于接收 MIDI 数据从 PC
- 厂商名称: My MIDI Device
- 产品名称: STM32 USB MIDI
- VID: 0x0527
- PID: 0x0001

### 2. 主程序修改 (main.c)
添加了以下功能：
- USB MIDI 数据包结构定义
- `MIDI_SendNoteOn()` - 发送音符开消息
- `MIDI_SendNoteOff()` - 发送音符关消息
- `MIDI_SendControlChange()` - 发送控制器消息
- 自动演示：循环播放 C 大调音阶

## 扩展建议

### 添加物理按键
你可以在 main.c 中添加 GPIO 读取代码：
```c
// 在 main 循环中添加
if (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_0) == GPIO_PIN_RESET) {
    MIDI_SendNoteOn(0, 60, 100);  // 按下按钮发送 C4
    HAL_Delay(100);
    MIDI_SendNoteOff(0, 60);
}
```

### 添加旋钮 (ADC)
使用 STM32 的 ADC 读取电位器，发送 CC 消息：
```c
// 读取 ADC
HAL_ADC_Start(&hadc1);
HAL_ADC_PollForConversion(&hadc1, 100);
uint16_t adcValue = HAL_ADC_GetValue(&hadc1);

// 映射到 0-127 发送 CC
uint8_t ccValue = adcValue / 32;
MIDI_SendControlChange(0, 7, ccValue);  // 控制音量
```

## 故障排除

### 设备无法识别
- 检查 USB 线是否完好
- 确保 D+ 引脚有 1.5k 上拉电阻
- 检查晶振是否正确起振（8MHz 外部晶振）
- 使用设备管理器查看是否有未知设备

### MIDI 无响应
- 检查 DAW 软件是否正确配置 MIDI 输入
- 确保选择了正确的 MIDI 通道
- 检查乐器插件是否正确加载

### 编译错误
- 确保使用最新版本的 STM32CubeF1 固件库
- 检查 USB 设备库是否正确配置

## 技术细节

### USB MIDI 数据包格式
```
| Cable Number (4 bits) | Code Index Number (4 bits) | MIDI 0 | MIDI 1 | MIDI 2 |
```

### Code Index Number (CIN) 值
- 0x08: Note Off
- 0x09: Note On
- 0x0B: Control Change
- 0x0C: Program Change

## 参考资料

- [USB MIDI 规范](https://www.usb.org/sites/default/files/midi10.pdf)
- [MIDI 消息格式](https://www.midi.org/specifications-old/item/table-1-summary-of-midi-message)
- STM32 USB 设备库文档

## 作者

修改: Claude Code Assistant
日期: 2026-03-16
