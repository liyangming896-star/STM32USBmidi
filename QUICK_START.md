# STM32 USB MIDI 快速开始指南

## 5分钟快速上手

### 步骤 1: 硬件准备 (1分钟)
```
必需:
- STM32F103C8T6 开发板 (Blue Pill)
- USB 数据线

可选 (用于触摸屏控制):
- RT1052 开发板 + 5寸触摸屏
- 杜邦线 3根 (TX, GND, 3.3V)
```

### 步骤 2: 编译下载 (2分钟)

#### 使用 Keil MDK:
1. 打开 `MDK-ARM/midi1.uvprojx`
2. 点击 "Build" 按钮 (或按 F7)
3. 连接 ST-Link
4. 点击 "Download" 按钮 (或按 F8)

#### 使用 STM32CubeIDE:
1. File → Import → Existing Projects into Workspace
2. 选择项目目录
3. 右键项目 → Build Project
4. Run → Debug

### 步骤 3: USB 连接测试 (1分钟)

1. 用 USB 线连接 STM32 到电脑
2. 观察 PC13 LED:
   - **闪烁** = 正在初始化
   - **常亮** = USB 连接成功
   - **熄灭** = 错误

3. 听到 C-E-G 和弦 = MIDI 工作正常！

### 步骤 4: DAW 设置 (1分钟)

#### FL Studio:
```
Options → MIDI Settings
→ Input: 选择 "USB Audio Device"
→ 勾选 "Enable"
→ 创建乐器轨道
```

#### Ableton Live:
```
Preferences → Link MIDI
→ MIDI Ports: Input "USB Audio Device" → ON
→ 创建 MIDI 轨道
```

---

## 串口测试 (无需触摸屏)

### 硬件连接
```
USB转TTL模块    STM32
    TX    →    PA3 (RX)
   GND    →    GND
```

### 串口助手设置
- 波特率: **115200**
- 数据位: **8**
- 停止位: **1**
- 校验: **无**
- 发送: **十六进制 (HEX)**

### 发送测试音符
复制以下十六进制数据发送：

```
90 3C 64 58    <- 按下 C4 (中央C)
```
等待 500ms 后发送：
```
80 3C 00 BC    <- 释放 C4
```

听到音符 = 串口通信成功！

---

## 连接 RT1052 触摸屏

### 硬件连接
```
RT1052          STM32
  TX    →       PA3 (RX)
 GND    →       GND
3.3V    →       3.3V (可选)
```

### RT1052 代码
```c
// 初始化 UART
UART_Init();

// 发送 Note On (C4, 力度100)
MIDI_SendToSTM32(0x90, 60, 100);

// 发送 Note Off
MIDI_SendToSTM32(0x80, 60, 0);
```

详见 [RT1052_PROTOCOL.md](RT1052_PROTOCOL.md)

---

## 常见问题速查

### Q: USB 设备不识别？
**A:**
1. 检查 USB 线 (必须是数据线)
2. Blue Pill 需要焊接 1.5k 电阻上拉 D+ 到 3.3V
3. 重新插拔，等待驱动安装

### Q: 有 USB 但 MIDI 没声音？
**A:**
1. DAW 中选择正确的 MIDI 输入设备
2. 乐器轨道要加载音色 (钢琴/合成器)
3. 检查 MIDI 输入监控是否开启

### Q: 串口发送数据没反应？
**A:**
1. 确认波特率 115200
2. 确认发送的是十六进制数据
3. 检查校验和计算是否正确

### Q: 音符卡住不停止？
**A:**
1. 确保发送了 Note Off 消息
2. 在 DAW 中点击 "Panic" 按钮
3. 重新插拔 USB

---

## 项目文件导航

| 文件 | 用途 |
|------|------|
| [README.md](README.md) | 项目完整说明 |
| [README_MIDI.md](README_MIDI.md) | USB MIDI 技术细节 |
| [RT1052_PROTOCOL.md](RT1052_PROTOCOL.md) | RT1052 协议和代码 |
| [TEST_GUIDE.md](TEST_GUIDE.md) | 详细测试指南 |
| [PIANO_KEYS_REF.md](PIANO_KEYS_REF.md) | 音符编号参考表 |
| [QUICK_START.md](QUICK_START.md) | 本文件 |

---

## 下一步

- [ ] 测试串口发送不同音符
- [ ] 在 RT1052 上实现触摸屏钢琴
- [ ] 添加弯音轮和调制轮
- [ ] 实现八度切换功能
- [ ] 添加力度感应

---

## 技术支持

如有问题，请检查：
1. [TEST_GUIDE.md](TEST_GUIDE.md) 的故障排除章节
2. 确认硬件连接正确
3. 使用串口助手验证数据格式

祝使用愉快！
