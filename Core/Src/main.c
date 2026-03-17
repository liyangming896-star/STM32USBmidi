/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : USB MIDI Controller with UART input from RT1052
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "rtc.h"
#include "usart.h"
#include "usb_device.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "usbd_audio_if.h"
#include <string.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* MIDI 定义 */
#define MIDI_NOTE_ON        0x90
#define MIDI_NOTE_OFF       0x80
#define MIDI_CONTROL_CHANGE 0xB0
#define MIDI_PROGRAM_CHANGE 0xC0

/* 串口协议定义 */
#define UART_RX_BUFFER_SIZE 64
#define MIDI_MSG_SIZE       4       /* 协议帧长度: [命令, 音符, 力度, 校验] */
#define MIDI_CMD_NOTE_ON    0x90
#define MIDI_CMD_NOTE_OFF   0x80

/* 钢琴键盘配置 - 7个八度 */
#define PIANO_START_NOTE    24      /* C1 = 24, 可以从低音开始 */
#define PIANO_OCTAVES       7       /* 7个八度 */
#define PIANO_TOTAL_KEYS    84      /* 7 * 12 = 84键 */

/* 状态指示 */
#define LED_USB_READY       GPIO_PIN_13   /* PC13 作为USB就绪指示 (板载LED通常在这里) */
#define LED_PORT            GPIOC

/* 按键测试配置 - 使用PA0作为测试按键 (常见开发板配置) */
#define BUTTON_TEST_PIN     GPIO_PIN_0
#define BUTTON_PORT         GPIOA
#define BUTTON_DEBOUNCE_MS  20            /* 按键消抖时间 */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
extern USBD_HandleTypeDef hUsbDeviceFS;

/* USB MIDI 事件包结构 */
typedef struct {
    uint8_t cin;        /* Cable Number (高4位) + Code Index Number (低4位) */
    uint8_t midi[3];    /* MIDI 消息 */
} USB_MIDI_EventPacket_t;

/* 串口接收缓冲区 */
volatile uint8_t uart_rx_buffer[UART_RX_BUFFER_SIZE];
volatile uint8_t uart_rx_head = 0;      /* 写入位置 */
volatile uint8_t uart_rx_tail = 0;      /* 读取位置 */
volatile uint8_t midi_parse_state = 0;  /* 解析状态机 */
volatile uint8_t midi_msg_buffer[MIDI_MSG_SIZE];
volatile uint8_t midi_msg_index = 0;

/* 当前按下的音符状态表 (用于防止重复发送和漏发Note Off) */
uint8_t note_playing[128] = {0};

/* USB连接状态 */
volatile uint8_t usb_ready = 0;

/* 统计信息 */
volatile uint32_t midi_notes_sent = 0;
volatile uint32_t uart_bytes_received = 0;

/* 按键测试相关 */
volatile uint8_t button_test_mode = 1;      /* 1=启用按键测试模式, 0=仅串口模式 */
volatile uint8_t button_last_state = 1;     /* 按键上一次状态 (1=松开) */
volatile uint32_t button_last_tick = 0;     /* 上次按键时间戳 */
volatile uint8_t button_test_note = 60;     /* 测试音符 C4 */
volatile uint8_t button_pressed_sent = 0;   /* 防止重复发送标记 */
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
void MIDI_SendNoteOn(uint8_t channel, uint8_t note, uint8_t velocity);
void MIDI_SendNoteOff(uint8_t channel, uint8_t note);
void MIDI_ProcessUartMessage(uint8_t *msg);
void UART_StartReceive(void);
void ProcessReceivedByte(uint8_t byte);
void LED_Init(void);
void LED_SetStatus(uint8_t status);
void Button_TestInit(void);
void Button_TestProcess(void);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/**
 * @brief 发送 USB MIDI Note On 消息
 * @param channel: MIDI 通道 (0-15)
 * @param note: 音符编号 (0-127)
 * @param velocity: 力度 (0-127)
 */
void MIDI_SendNoteOn(uint8_t channel, uint8_t note, uint8_t velocity)
{
    USB_MIDI_EventPacket_t packet;

    if (note > 127 || velocity > 127) return;

    packet.cin = 0x09;                              /* CIN = 9 (Note On) */
    packet.midi[0] = MIDI_NOTE_ON | (channel & 0x0F);
    packet.midi[1] = note;
    packet.midi[2] = velocity;

    /* 标记音符为按下状态 */
    note_playing[note] = 1;

    /* 通过 USB 发送 */
    if (usb_ready && hUsbDeviceFS.dev_state == USBD_STATE_CONFIGURED) {
        USBD_MIDI_SendData(&hUsbDeviceFS, (uint8_t*)&packet, sizeof(packet));
        midi_notes_sent++;
    }
}

/**
 * @brief 发送 USB MIDI Note Off 消息
 * @param channel: MIDI 通道 (0-15)
 * @param note: 音符编号 (0-127)
 */
void MIDI_SendNoteOff(uint8_t channel, uint8_t note)
{
    USB_MIDI_EventPacket_t packet;

    if (note > 127) return;

    packet.cin = 0x08;                              /* CIN = 8 (Note Off) */
    packet.midi[0] = MIDI_NOTE_OFF | (channel & 0x0F);
    packet.midi[1] = note;
    packet.midi[2] = 0x00;

    /* 清除音符按下状态 */
    note_playing[note] = 0;

    /* 通过 USB 发送 */
    if (usb_ready && hUsbDeviceFS.dev_state == USBD_STATE_CONFIGURED) {
        USBD_MIDI_SendData(&hUsbDeviceFS, (uint8_t*)&packet, sizeof(packet));
    }
}

/**
 * @brief 处理从RT1052接收到的MIDI消息
 * @param msg: 4字节消息 [命令, 音符, 力度, 校验]
 * 协议:
 *   - 字节0: 命令 (0x90=Note On, 0x80=Note Off)
 *   - 字节1: 音符编号 (0-127)
 *   - 字节2: 力度 (0-127)
 *   - 字节3: 校验和 = 字节0 ^ 字节1 ^ 字节2
 */
void MIDI_ProcessUartMessage(uint8_t *msg)
{
    uint8_t cmd = msg[0];
    uint8_t note = msg[1];
    uint8_t velocity = msg[2];
    uint8_t checksum = msg[3];

    /* 校验检查 */
    if (checksum != (cmd ^ note ^ velocity)) {
        /* 校验失败，忽略这条消息 */
        return;
    }

    /* 检查音符范围 */
    if (note > 127) return;

    /* 处理命令 */
    switch (cmd) {
        case MIDI_CMD_NOTE_ON:
            /* 力度为0也表示Note Off */
            if (velocity == 0) {
                MIDI_SendNoteOff(0, note);
            } else {
                /* 如果音符已经在播放，先发送Note Off */
                if (note_playing[note]) {
                    MIDI_SendNoteOff(0, note);
                    HAL_Delay(1);  /* 短暂延迟 */
                }
                MIDI_SendNoteOn(0, note, velocity);
            }
            break;

        case MIDI_CMD_NOTE_OFF:
            MIDI_SendNoteOff(0, note);
            break;

        default:
            /* 未知命令，忽略 */
            break;
    }
}

/**
 * @brief 处理接收到的单个字节，实现简单的状态机解析
 * @param byte: 接收到的字节
 *
 * 解析状态机:
 * State 0: 等待命令字节 (0x80 或 0x90)
 * State 1: 接收音符字节
 * State 2: 接收力度字节
 * State 3: 接收校验和并处理
 */
void ProcessReceivedByte(uint8_t byte)
{
    switch (midi_parse_state) {
        case 0:  /* 等待命令字节 */
            if (byte == MIDI_CMD_NOTE_ON || byte == MIDI_CMD_NOTE_OFF) {
                midi_msg_buffer[0] = byte;
                midi_msg_index = 1;
                midi_parse_state = 1;
            }
            /* 如果不是命令字节，保持状态0继续等待 */
            break;

        case 1:  /* 接收音符字节 */
            midi_msg_buffer[1] = byte;
            midi_parse_state = 2;
            break;

        case 2:  /* 接收力度字节 */
            midi_msg_buffer[2] = byte;
            midi_parse_state = 3;
            break;

        case 3:  /* 接收校验和并处理 */
            midi_msg_buffer[3] = byte;
            /* 处理完整的消息 */
            MIDI_ProcessUartMessage((uint8_t*)midi_msg_buffer);
            /* 重置状态机 */
            midi_parse_state = 0;
            midi_msg_index = 0;
            break;

        default:
            midi_parse_state = 0;
            break;
    }
}

/**
 * @brief 初始化LED (使用PC13板载LED)
 */
void LED_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    __HAL_RCC_GPIOC_CLK_ENABLE();

    /* 配置PC13为输出 (板载LED) */
    GPIO_InitStruct.Pin = GPIO_PIN_13;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET);  /* LED默认关闭 (低电平点亮) */
}

/**
 * @brief 设置LED状态
 * @param status: 0=关闭, 1=点亮
 */
void LED_SetStatus(uint8_t status)
{
    if (status) {
        HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_RESET);  /* 点亮 */
    } else {
        HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET);    /* 熄灭 */
    }
}

/**
 * @brief 启动串口中断接收
 */
void UART_StartReceive(void)
{
    /* 启动中断接收，每次接收1个字节 */
    HAL_UART_Receive_IT(&huart2, (uint8_t*)&uart_rx_buffer[uart_rx_head], 1);
}

/**
 * @brief 串口接收完成回调函数
 */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART2) {
        /* 处理接收到的字节 */
        ProcessReceivedByte(uart_rx_buffer[uart_rx_head]);

        uart_bytes_received++;

        /* 移动到下一个缓冲区位置 */
        uart_rx_head = (uart_rx_head + 1) % UART_RX_BUFFER_SIZE;

        /* 继续接收下一个字节 */
        HAL_UART_Receive_IT(&huart2, (uint8_t*)&uart_rx_buffer[uart_rx_head], 1);
    }
}

/**
 * @brief 初始化测试按键 (PA0)
 */
void Button_TestInit(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE();

    /* 配置PA0为输入，上拉模式 */
    GPIO_InitStruct.Pin = BUTTON_TEST_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(BUTTON_PORT, &GPIO_InitStruct);
}

/**
 * @brief 按键测试处理函数
 * 检测按键按下/松开，发送对应的MIDI Note On/Off消息
 */
void Button_TestProcess(void)
{
    if (!button_test_mode) return;

    uint32_t current_tick = HAL_GetTick();

    /* 消抖检查 */
    if (current_tick - button_last_tick < BUTTON_DEBOUNCE_MS) {
        return;
    }

    /* 读取按键状态 (上拉输入，按下为低电平) */
    uint8_t button_state = HAL_GPIO_ReadPin(BUTTON_PORT, BUTTON_TEST_PIN);

    /* 检测下降沿 (按下) */
    if (button_last_state == 1 && button_state == 0) {
        button_last_tick = current_tick;
        button_last_state = 0;

        /* 发送 Note On */
        MIDI_SendNoteOn(0, button_test_note, 100);
        button_pressed_sent = 1;

        /* LED闪烁表示发送成功 */
        LED_SetStatus(0);  /* 熄灭 */
    }
    /* 检测上升沿 (松开) */
    else if (button_last_state == 0 && button_state == 1) {
        button_last_tick = current_tick;
        button_last_state = 1;

        /* 发送 Note Off */
        MIDI_SendNoteOff(0, button_test_note);
        button_pressed_sent = 0;

        /* LED恢复 */
        if (usb_ready) {
            LED_SetStatus(1);  /* 点亮 */
        }
    }
}

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{
    /* USER CODE BEGIN 1 */

    /* USER CODE END 1 */

    /* MCU Configuration--------------------------------------------------------*/

    /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
    HAL_Init();

    /* USER CODE BEGIN Init */

    /* USER CODE END Init */

    /* Configure the system clock */
    SystemClock_Config();

    /* USER CODE BEGIN SysInit */

    /* USER CODE END SysInit */

    /* Initialize all configured peripherals */
    MX_GPIO_Init();
    MX_RTC_Init();
    MX_USART2_UART_Init();
    MX_USB_DEVICE_Init();

    /* USER CODE BEGIN 2 */
    LED_Init();
    Button_TestInit();  /* 初始化按键测试 */

    /* 等待 USB 连接建立 */
    HAL_Delay(2000);

    /* 检查USB状态 */
    if (hUsbDeviceFS.dev_state == USBD_STATE_CONFIGURED) {
        usb_ready = 1;
        LED_SetStatus(1);  /* USB就绪，点亮LED */
    }

    /* 启动串口中断接收 */
    UART_StartReceive();

    /* 发送启动测试音符 */
    HAL_Delay(500);
    MIDI_SendNoteOn(0, 60, 100);  /* C4 */
    HAL_Delay(200);
    MIDI_SendNoteOff(0, 60);
    HAL_Delay(100);
    MIDI_SendNoteOn(0, 64, 100);  /* E4 */
    HAL_Delay(200);
    MIDI_SendNoteOff(0, 64);
    HAL_Delay(100);
    MIDI_SendNoteOn(0, 67, 100);  /* G4 */
    HAL_Delay(200);
    MIDI_SendNoteOff(0, 67);

    /* USER CODE END 2 */

    /* Infinite loop */
    /* USER CODE BEGIN WHILE */
    uint32_t last_status_tick = 0;
    uint32_t led_blink_tick = 0;
    uint8_t led_state = 0;

    while (1)
    {
        uint32_t current_tick = HAL_GetTick();

        /* 检查USB连接状态 */
        if (current_tick - last_status_tick >= 1000) {
            last_status_tick = current_tick;

            if (hUsbDeviceFS.dev_state == USBD_STATE_CONFIGURED) {
                if (!usb_ready) {
                    usb_ready = 1;
                    LED_SetStatus(1);
                }
            } else {
                if (usb_ready) {
                    usb_ready = 0;
                }
            }
        }

        /* USB未连接时LED闪烁提示 */
        if (!usb_ready) {
            if (current_tick - led_blink_tick >= 500) {
                led_blink_tick = current_tick;
                led_state = !led_state;
                LED_SetStatus(led_state);
            }
        }

        /* 主循环主要工作在中断中完成，这里可以添加其他任务 */
        /* 比如处理其他传感器输入、显示更新等 */

        /* 按键测试处理 (按下按键发送MIDI音符) */
        Button_TestProcess();

        /* 可选：添加看门狗喂狗代码 */
        /* HAL_IWDG_Refresh(&hiwdg); */

        /* USER CODE END WHILE */

        /* USER CODE BEGIN 3 */
    }
    /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
    RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};

    /** Initializes the RCC Oscillators according to the specified parameters
    * in the RCC_OscInitTypeDef structure.
    */
    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_LSI|RCC_OSCILLATORTYPE_HSE;
    RCC_OscInitStruct.HSEState = RCC_HSE_ON;
    RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
    RCC_OscInitStruct.HSIState = RCC_HSI_ON;
    RCC_OscInitStruct.LSIState = RCC_LSI_ON;
    RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
    RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
    {
        Error_Handler();
    }

    /** Initializes the CPU, AHB and APB buses clocks
    */
    RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                                |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
    RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
    RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

    if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
    {
        Error_Handler();
    }
    PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_RTC|RCC_PERIPHCLK_USB;
    PeriphClkInit.RTCClockSelection = RCC_RTCCLKSOURCE_LSI;
    PeriphClkInit.UsbClockSelection = RCC_USBCLKSOURCE_PLL_DIV1_5;
    if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK)
    {
        Error_Handler();
    }
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
    /* USER CODE BEGIN Error_Handler_Debug */
    /* User can add his own implementation to report the HAL error return state */
    __disable_irq();
    while (1)
    {
    }
    /* USER CODE END Error_Handler_Debug */
}

#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
    /* USER CODE BEGIN 6 */
    /* User can add his own implementation to report the file name and line number,
       ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
    /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
