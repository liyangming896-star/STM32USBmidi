# RT1052 与 STM32 USB MIDI 通信协议

## 概述

本文档描述RT1052触摸屏与STM32F103 USB MIDI设备之间的串口通信协议。

## 硬件连接

```
RT1052                    STM32F103
┌─────────┐               ┌─────────┐
│   TX    │ ───────────── │   PA3   │ (USART2_RX)
│   RX    │ ───────────── │   PA2   │ (USART2_TX) - 可选
│   GND   │ ───────────── │   GND   │
└─────────┘               └─────────┘

波特率: 115200
数据位: 8
停止位: 1
校验: 无
流控: 无
```

## 通信协议

### MIDI消息帧格式 (4字节)

| 字节 | 名称 | 说明 |
|------|------|------|
| 0 | 命令 (CMD) | 0x90=Note On, 0x80=Note Off |
| 1 | 音符 (NOTE) | 0-127，对应MIDI音符编号 |
| 2 | 力度 (VELOCITY) | 0-127，按键力度 |
| 3 | 校验和 (CHECKSUM) | CMD ^ NOTE ^ VELOCITY |

### 校验和计算

```c
uint8_t checksum = cmd ^ note ^ velocity;
```

### 音符编号对应表

MIDI音符编号与钢琴键对应关系：

| 音符编号 | 音名 | 频率(Hz) |
|----------|------|----------|
| 24 | C1 | 32.70 |
| 36 | C2 | 65.41 |
| 48 | C3 | 130.81 |
| 60 | C4 (中央C) | 261.63 |
| 72 | C5 | 523.25 |
| 84 | C6 | 1046.50 |
| 96 | C7 | 2093.00 |
| 108 | C8 | 4186.01 |

### 7度钢琴键盘布局

假设触摸屏上显示7个八度的钢琴键盘（84个白键+黑键）：

```
八度:  1       2       3       4       5       6       7
     ┌─┬─┬─┬─┬─┬─┬─┬─┬─┬─┬─┬─┬─┬─┬─┬─┬─┬─┬─┬─┬─┬─┬─┬─┐
键:   │ │ │ │ │ │ │ │ │ │ │ │ │ │ │ │ │ │ │ │ │ │ │ │
     │C│ │D│ │E│F│ │G│ │A│ │B│C│ │D│ │E│F│ │G│ │A│ │B│
     └─┴─┴─┴─┴─┴─┴─┴─┴─┴─┴─┴─┴─┴─┴─┴─┴─┴─┴─┴─┴─┴─┴─┴─┘

起始音符: C1 = 24
结束音符: B7 = 107
```

## RT1052 参考代码

### 1. 初始化串口

```c
#include "fsl_uart.h"

#define RT1052_UART          UART1
#define RT1052_UART_CLK_FREQ CLOCK_GetFreq(kCLOCK_IpgClk)
#define RT1052_BAUDRATE      115200

void UART_Init(void)
{
    uart_config_t config;
    UART_GetDefaultConfig(&config);
    config.baudRate_Bps = RT1052_BAUDRATE;
    config.parityMode = kUART_ParityDisabled;
    config.stopBitCount = kUART_OneStopBit;
    config.enableTx = true;
    config.enableRx = false;  // 单向通信，只发送

    UART_Init(RT1052_UART, &config, RT1052_UART_CLK_FREQ);
}
```

### 2. 发送MIDI消息函数

```c
/**
 * @brief 发送MIDI消息到STM32
 * @param cmd: 命令 (0x90=Note On, 0x80=Note Off)
 * @param note: 音符编号 (0-127)
 * @param velocity: 力度 (0-127)
 */
void MIDI_SendToSTM32(uint8_t cmd, uint8_t note, uint8_t velocity)
{
    uint8_t msg[4];
    msg[0] = cmd;
    msg[1] = note;
    msg[2] = velocity;
    msg[3] = cmd ^ note ^ velocity;  // 校验和

    UART_WriteBlocking(RT1052_UART, msg, 4);
}
```

### 3. 触摸屏钢琴键处理

```c
/* 钢琴键结构 */
typedef struct {
    uint16_t x;
    uint16_t y;
    uint16_t width;
    uint16_t height;
    uint8_t note;        // MIDI音符编号
    uint8_t is_black;    // 是否为黑键
    uint8_t is_pressed;  // 当前是否被按下
} PianoKey_t;

/* 7个八度的钢琴键盘 */
#define OCTAVE_COUNT 7
#define KEYS_PER_OCTAVE 12
#define TOTAL_KEYS (OCTAVE_COUNT * KEYS_PER_OCTAVE)

PianoKey_t piano_keys[TOTAL_KEYS];

/**
 * @brief 初始化钢琴键盘布局
 * @param start_x: 起始X坐标
 * @param start_y: 起始Y坐标
 * @param white_key_width: 白键宽度
 * @param key_height: 键高度
 */
void Piano_InitKeys(uint16_t start_x, uint16_t start_y,
                    uint16_t white_key_width, uint16_t key_height)
{
    uint8_t note = 24;  // 从C1开始

    for (int octave = 0; octave < OCTAVE_COUNT; octave++) {
        for (int key = 0; key < KEYS_PER_OCTAVE; key++) {
            int index = octave * KEYS_PER_OCTAVE + key;
            piano_keys[index].note = note + index;
            piano_keys[index].is_pressed = 0;

            /* 计算键位置 (简化版本，实际需要更复杂的布局算法) */
            if (key == 0 || key == 2 || key == 4 || key == 5 || key == 7 || key == 9 || key == 11) {
                /* 白键 */
                piano_keys[index].is_black = 0;
                piano_keys[index].width = white_key_width;
                piano_keys[index].height = key_height;
            } else {
                /* 黑键 */
                piano_keys[index].is_black = 1;
                piano_keys[index].width = white_key_width * 2 / 3;
                piano_keys[index].height = key_height * 2 / 3;
            }
        }
    }
}

/**
 * @brief 处理触摸屏按下事件
 * @param touch_x: 触摸X坐标
 * @param touch_y: 触摸Y坐标
 */
void Piano_HandleTouchDown(uint16_t touch_x, uint16_t touch_y)
{
    for (int i = 0; i < TOTAL_KEYS; i++) {
        if (touch_x >= piano_keys[i].x &&
            touch_x < piano_keys[i].x + piano_keys[i].width &&
            touch_y >= piano_keys[i].y &&
            touch_y < piano_keys[i].y + piano_keys[i].height) {

            if (!piano_keys[i].is_pressed) {
                piano_keys[i].is_pressed = 1;

                /* 发送Note On消息，力度固定或根据触摸压力 */
                uint8_t velocity = 100;  // 可改为根据触摸面积计算
                MIDI_SendToSTM32(0x90, piano_keys[i].note, velocity);

                /* 更新显示 */
                Piano_DrawKey(i, 1);  // 1=按下状态
            }
            break;
        }
    }
}

/**
 * @brief 处理触摸屏释放事件
 * @param touch_x: 释放X坐标
 * @param touch_y: 释放Y坐标
 */
void Piano_HandleTouchUp(uint16_t touch_x, uint16_t touch_y)
{
    for (int i = 0; i < TOTAL_KEYS; i++) {
        if (piano_keys[i].is_pressed) {
            piano_keys[i].is_pressed = 0;

            /* 发送Note Off消息 */
            MIDI_SendToSTM32(0x80, piano_keys[i].note, 0);

            /* 更新显示 */
            Piano_DrawKey(i, 0);  // 0=释放状态
        }
    }
}
```

### 4. 主循环示例

```c
int main(void)
{
    /* 初始化硬件 */
    BOARD_InitPins();
    BOARD_BootClockRUN();
    BOARD_InitDebugConsole();

    /* 初始化UART和触摸屏 */
    UART_Init();
    TouchScreen_Init();
    Piano_InitKeys(10, 100, 20, 120);  // 初始化键盘布局

    /* 绘制钢琴界面 */
    Piano_DrawKeyboard();

    while (1) {
        /* 读取触摸屏状态 */
        TouchScreen_Read(&touch_data);

        if (touch_data.is_pressed) {
            Piano_HandleTouchDown(touch_data.x, touch_data.y);
        } else {
            /* 检查之前按下的键是否已释放 */
            Piano_HandleTouchUp(touch_data.x, touch_data.y);
        }

        /* 延时防抖动 */
        SDK_DelayAtLeastUs(1000, SystemCoreClock);
    }
}
```

## 注意事项

### 1. 触摸防抖动
触摸屏可能存在抖动，建议在RT1052端做软件消抖：

```c
#define DEBOUNCE_TIME_MS 10

static uint32_t last_touch_time = 0;

void Piano_HandleTouchDown(uint16_t touch_x, uint16_t touch_y)
{
    uint32_t current_time = GetTickCount();
    if (current_time - last_touch_time < DEBOUNCE_TIME_MS) {
        return;  // 忽略抖动
    }
    last_touch_time = current_time;

    /* 处理触摸... */
}
```

### 2. 多指触摸
如果触摸屏支持多点触摸，需要维护多个触摸点状态：

```c
#define MAX_TOUCH_POINTS 5

typedef struct {
    uint16_t x;
    uint16_t y;
    uint8_t is_pressed;
    uint8_t assigned_key;  // 当前分配的钢琴键索引
} TouchPoint_t;

TouchPoint_t touch_points[MAX_TOUCH_POINTS];
```

### 3. 力度感应
如果触摸屏支持压力感应，可以将压力值映射到MIDI力度：

```c
uint8_t MapPressureToVelocity(uint16_t pressure)
{
    /* 映射压力值到0-127 */
    if (pressure > 4095) pressure = 4095;
    return (uint8_t)(pressure / 32);  // 4096/32 = 128
}
```

## 调试建议

### 1. 使用串口助手验证
在连接STM32之前，先用PC串口助手验证RT1052发送的数据格式是否正确。

### 2. 调试信息输出
在RT1052端添加调试输出：

```c
void MIDI_SendToSTM32(uint8_t cmd, uint8_t note, uint8_t velocity)
{
    uint8_t msg[4];
    msg[0] = cmd;
    msg[1] = note;
    msg[2] = velocity;
    msg[3] = cmd ^ note ^ velocity;

    printf("MIDI: CMD=0x%02X, NOTE=%d, VEL=%d, CHK=0x%02X\r\n",
           cmd, note, velocity, msg[3]);

    UART_WriteBlocking(RT1052_UART, msg, 4);
}
```

### 3. 指示灯
在RT1052端添加LED指示灯：
- 绿色LED: 系统运行正常
- 红色LED: 串口发送错误
- 蓝色LED: 触摸事件

## 故障排除

| 问题 | 可能原因 | 解决方案 |
|------|----------|----------|
| STM32无MIDI输出 | 串口未连接 | 检查TX/RX连接和波特率 |
| 音符错乱 | 校验失败 | 检查校验和计算 |
| 延迟大 | 触摸采样率低 | 优化触摸屏读取频率 |
| 漏音符 | 防抖动时间过长 | 缩短消抖时间 |
| 音符卡住 | Note Off未发送 | 确保释放时发送Note Off |

## 扩展功能

### 1. 添加弯音轮
```c
void MIDI_SendPitchBend(int16_t value)
{
    /* 弯音值范围: -8192 到 +8191 */
    uint8_t lsb = (value + 8192) & 0x7F;
    uint8_t msb = ((value + 8192) >> 7) & 0x7F;

    uint8_t msg[4];
    msg[0] = 0xE0;  /* Pitch Bend命令 */
    msg[1] = lsb;
    msg[2] = msb;
    msg[3] = msg[0] ^ msg[1] ^ msg[2];

    UART_WriteBlocking(RT1052_UART, msg, 4);
}
```

### 2. 添加调制轮
```c
void MIDI_SendModulation(uint8_t value)
{
    uint8_t msg[4];
    msg[0] = 0xB0;  /* Control Change */
    msg[1] = 0x01;  /* Modulation Wheel */
    msg[2] = value;
    msg[3] = msg[0] ^ msg[1] ^ msg[2];

    UART_WriteBlocking(RT1052_UART, msg, 4);
}
```

### 3. 八度切换
添加按钮切换显示的八度范围：

```c
void Piano_SetOctaveOffset(int8_t offset)
{
    octave_offset = offset;
    Piano_InitKeys(...);  // 重新初始化键盘
    Piano_DrawKeyboard();  // 重绘键盘
}
```
