/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2023 STMicroelectronics.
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
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "my_lcd1602.h"
#include <stdbool.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
typedef enum {
    DINO_AIR = 0,
    DINO_GROUND = 1
} DinoPos_t;

typedef enum {
    EVENT_NONE = 0,
    EVENT_JUMP
} ButtonEvent_t;

typedef struct {
    DinoPos_t pos;
    uint8_t jump_ticks;
    uint8_t anim_step;
    uint16_t score;
    char ground[16];
    bool is_game_over;
} DinoGame_t;
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
I2C_HandleTypeDef hi2c1;

/* Definitions for defaultTask */
osThreadId_t defaultTaskHandle;
const osThreadAttr_t defaultTask_attributes = {
  .name = "defaultTask",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* USER CODE BEGIN PV */
LCD1602_Handle_t lcd;
DinoGame_t game;

// 4 組 5x8 點陣字元圖形
const uint8_t DINO_RUN1[8] = {
    0b00111,
	0b00101,
	0b00111,
	0b10110,
    0b11111,
	0b01110,
	0b01010,
	0b01000
};

const uint8_t DINO_RUN2[8] = {
    0b00111,
	0b00101,
	0b00111,
	0b10110,
    0b11111,
	0b01110,
	0b01010,
	0b00010
};

const uint8_t DINO_JUMP[8] = {
    0b00111,
	0b00101,
	0b00111,
	0b10110,
    0b11111,
	0b01110,
	0b10001,
	0b00000
};

const uint8_t CACTUS[8] = {
    0b00100,
	0b01110,
	0b11111,
	0b11111,
    0b01110,
	0b01110,
	0b11111,
	0b11111
};

// FreeRTOS 物件
QueueHandle_t xButtonQueue;
TaskHandle_t xInputTaskHandle = NULL;
TaskHandle_t xGameTaskHandle = NULL;

// Register-level UART CLI 與動態速度控制
#define UART_RX_BUF_SIZE 64
uint8_t g_uart_rx_buf[UART_RX_BUF_SIZE];
volatile uint32_t g_game_speed_ms = 380;

QueueHandle_t xCLIQueue;
TaskHandle_t xCLITaskHandle = NULL;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_I2C1_Init(void);
void StartDefaultTask(void *argument);

/* USER CODE BEGIN PFP */
void Task_Input(void *argument);
void Task_Game(void *argument);
void Task_CLI(void *argument);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

// 輸出?���?字�?�至 1602 (?��?��?��訂�?��?? 0~7 ??��??�� ASCII)
void LCD_PutChar(uint8_t c) {
    LCD1602_WriteChar(&lcd, c);
}


// ??�置??�戲資�??
void Game_Reset(void) {
    game.pos = DINO_GROUND;
    game.jump_ticks = 0;
    game.anim_step = 0;
    game.score = 0;
    game.is_game_over = false;
    memset(game.ground, ' ', 16);
    LCD1602_Clear(&lcd);
}

void My_UART1_Register_Init(void)
{
    // 1. 開啟 GPIOA (Bit 0)、DMA2 (Bit 22)、USART1 (Bit 4) 時脈
    RCC->AHB1ENR |= (1 << 0) | (1 << 22);
    RCC->APB2ENR |= (1 << 4);

    // 2. 配置 PA9 (TX) 與 PA10 (RX) 為複用功能 AF7
    GPIOA->MODER &= ~((3 << (9 * 2)) | (3 << (10 * 2)));
    GPIOA->MODER |=  ((2 << (9 * 2)) | (2 << (10 * 2)));
    GPIOA->AFR[1] &= ~((0xF << ((9 - 8) * 4)) | (0xF << ((10 - 8) * 4)));
    GPIOA->AFR[1] |=  ((7   << ((9 - 8) * 4)) | (7   << ((10 - 8) * 4)));

    // 3. 設定鮑率 115200 (16MHz HSI 時脈下)
    USART1->BRR = 0x008B;

    // 4. 開啟 DMA 接收 (DMAR) 與 USART1 (UE, IDLEIE, TE, RE)
    USART1->CR3 |= (1 << 6);
    USART1->CR1 = (1 << 13) | (1 << 4) | (1 << 3) | (1 << 2);

    // 5. 配置 DMA2 Stream 2, Channel 4 (對應 USART1_RX)
    DMA2_Stream2->CR = 0;
    while (DMA2_Stream2->CR & (1 << 0));

    DMA2_Stream2->PAR  = (uint32_t)&(USART1->DR);
    DMA2_Stream2->M0AR = (uint32_t)g_uart_rx_buf;
    DMA2_Stream2->NDTR = UART_RX_BUF_SIZE;

    DMA2_Stream2->CR |= (4 << 25) | (1 << 10) | (1 << 8); // Ch4, MINC, CIRC
    DMA2_Stream2->CR |= (1 << 0);                         // Enable DMA

    // 6. NVIC 啟用 USART1 中斷 (優先級 6，符合 FreeRTOS 管理範圍)
    NVIC_SetPriority(USART1_IRQn, 6);
    NVIC_EnableIRQ(USART1_IRQn);
}

void My_UART1_SendChar(char c)
{
    while (!(USART1->SR & (1 << 7)));
    USART1->DR = (uint8_t)c;
}

void My_UART1_SendString(const char *str)
{
    while (*str)
    {
        My_UART1_SendChar(*str++);
    }
}

void USART1_IRQHandler(void)
{
    if (USART1->SR & (1 << 4)) // IDLE 空閒中斷觸發
    {
        volatile uint32_t dummy = USART1->SR;
        dummy = USART1->DR;
        (void)dummy;

        uint16_t rx_len = UART_RX_BUF_SIZE - (uint16_t)(DMA2_Stream2->NDTR);

        if (rx_len > 0 && rx_len < UART_RX_BUF_SIZE)
        {
            g_uart_rx_buf[rx_len] = '\0';
            BaseType_t xHigherPriorityTaskWoken = pdFALSE;
            xQueueSendFromISR(xCLIQueue, g_uart_rx_buf, &xHigherPriorityTaskWoken);
            portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
        }

        // 重設 DMA 計數器，讓下一筆指令從頭寫入
        DMA2_Stream2->CR &= ~(1 << 0);
        while (DMA2_Stream2->CR & (1 << 0));
        DMA2_Stream2->NDTR = UART_RX_BUF_SIZE;
        DMA2_Stream2->CR |= (1 << 0);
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
  MX_I2C1_Init();
  /* USER CODE BEGIN 2 */
  if (LCD1602_Init(&lcd, &hi2c1, 0x27)) {
        HAL_GPIO_WritePin(GPIOD, GPIO_PIN_12, GPIO_PIN_SET);

        LCD1602_CreateCustomChar(&lcd, 0, DINO_RUN1);
        LCD1602_CreateCustomChar(&lcd, 1, DINO_RUN2);
        LCD1602_CreateCustomChar(&lcd, 2, DINO_JUMP);
        LCD1602_CreateCustomChar(&lcd, 3, CACTUS);

        Game_Reset();
    } else {
        HAL_GPIO_WritePin(GPIOD, GPIO_PIN_14, GPIO_PIN_SET);
        while(1);
    }

    // 1. 建立佇列
    xButtonQueue = xQueueCreate(3, sizeof(ButtonEvent_t));
    xCLIQueue    = xQueueCreate(2, UART_RX_BUF_SIZE);

    // 2. 初始化純暫存器 UART1 + DMA
    My_UART1_Register_Init();
    My_UART1_SendString("\r\nDino CLI Ready! Commands: jump / speed <ms> / status\r\n> ");

    // 3. 建立三個任務
    xTaskCreate(Task_Input, "InputTask", 128, NULL, 3, &xInputTaskHandle);
    xTaskCreate(Task_Game,  "GameTask",  256, NULL, 2, &xGameTaskHandle);
    xTaskCreate(Task_CLI,   "CLITask",   256, NULL, 2, &xCLITaskHandle);
    /* USER CODE END 2 */

    /* Infinite loop */
    /* USER CODE BEGIN WHILE */

    /* USER CODE END WHILE */

  /* Init scheduler */
  osKernelInitialize();

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */
  /* USER CODE END RTOS_MUTEX */

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of defaultTask */
  defaultTaskHandle = osThreadNew(StartDefaultTask, NULL, &defaultTask_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
  /* add threads, ... */
  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  /* add events, ... */
  /* USER CODE END RTOS_EVENTS */

  /* Start scheduler */
  osKernelStart();
  /* We should never get here as control is now taken by the scheduler */
  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
    {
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

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_NONE;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief I2C1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_I2C1_Init(void)
{

  /* USER CODE BEGIN I2C1_Init 0 */

  /* USER CODE END I2C1_Init 0 */

  /* USER CODE BEGIN I2C1_Init 1 */

  /* USER CODE END I2C1_Init 1 */
  hi2c1.Instance = I2C1;
  hi2c1.Init.ClockSpeed = 100000;
  hi2c1.Init.DutyCycle = I2C_DUTYCYCLE_2;
  hi2c1.Init.OwnAddress1 = 0;
  hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c1.Init.OwnAddress2 = 0;
  hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN I2C1_Init 2 */

  /* USER CODE END I2C1_Init 2 */

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
/* USER CODE BEGIN MX_GPIO_Init_1 */
/* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pins : PA0 PA1 */
  GPIO_InitStruct.Pin = GPIO_PIN_0|GPIO_PIN_1;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

/* USER CODE BEGIN MX_GPIO_Init_2 */
/* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

/**
  * @brief  按鍵輸入掃描任務 (高優先級，快速反應)
  */
void Task_Input(void *argument)
{
    uint8_t last_state = GPIO_PIN_RESET;

    for (;;)
    {
        uint8_t current_state = HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_0);

        // 偵測 Rising Edge
        if (current_state == GPIO_PIN_SET && last_state == GPIO_PIN_RESET)
        {
            ButtonEvent_t evt = EVENT_JUMP;
            // 非阻塞式傳入佇列 (Wait 0 ticks)，若滿了直接忽略
            xQueueSend(xButtonQueue, &evt, 0);
        }
        last_state = current_state;

        // 任務休眠 10ms (釋放 CPU 給其他任務，同時達到消抖效果)
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

/**
  * @brief  遊戲主邏輯與畫面刷新任務 (以固定時間間隔推進)
  */
void Task_Game(void *argument)
{
    TickType_t xLastWakeTime = xTaskGetTickCount();

    for (;;)
    {
        // 1. 檢查是否有按鍵事件傳入
        ButtonEvent_t evt;
        if (xQueueReceive(xButtonQueue, &evt, 0) == pdPASS)
        {
            if (evt == EVENT_JUMP)
            {
                if (game.is_game_over)
                {
                    Game_Reset();
                }
                else if (game.pos == DINO_GROUND)
                {
                    game.pos = DINO_AIR;
                    game.jump_ticks = 2; // 空中滯留 2 個節拍
                }
            }
        }

        // 2. 推進世界節拍 (若非 Game Over)
        if (!game.is_game_over)
        {
            // 滯空計時
            if (game.pos == DINO_AIR)
            {
                if (game.jump_ticks > 0)
                {
                    game.jump_ticks--;
                }
                else
                {
                    game.pos = DINO_GROUND;
                }
            }

            // 地面向左推移
            for (int i = 0; i < 15; i++)
            {
                game.ground[i] = game.ground[i + 1];
            }

            // 產生仙人掌
            static uint8_t spawn_cd = 0;
            if (spawn_cd == 0 && (rand() % 4 == 0))
            {
                game.ground[15] = 3; // 自訂字元 3: CACTUS
                spawn_cd = 4;
            }
            else
            {
                game.ground[15] = ' ';
                if (spawn_cd > 0) spawn_cd--;
            }

            // 碰撞判定
            if (game.pos == DINO_GROUND && game.ground[1] == 3)
            {
                game.is_game_over = true;
                LCD1602_Clear(&lcd);
                LCD1602_SetCursor(&lcd, 3, 0);
                LCD1602_Print(&lcd, "GAME OVER!");
                LCD1602_SetCursor(&lcd, 2, 1);
                LCD1602_Print(&lcd, "Press to retry");

                // 跳至下一週期等待按鍵
                vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(g_game_speed_ms));
                continue;
            }

            game.score++;
            game.anim_step = !game.anim_step;

            // 渲染第 0 行 (空中)
            LCD1602_SetCursor(&lcd, 0, 0);
            for (int i = 0; i < 12; i++)
            {
                if (i == 1 && game.pos == DINO_AIR)
                {
                    LCD_PutChar(2);
                }
                else
                {
                    LCD_PutChar(' ');
                }
            }
            // 右上角分數
            LCD1602_SetCursor(&lcd, 12, 0);
            char score_buf[5];
            sprintf(score_buf, "%4d", game.score);
            LCD1602_Print(&lcd, score_buf);

            // 渲染第 1 行 (地面)
            LCD1602_SetCursor(&lcd, 0, 1);
            for (int i = 0; i < 16; i++)
            {
                if (i == 1 && game.pos == DINO_GROUND)
                {
                    LCD_PutChar(game.anim_step ? 0 : 1);
                }
                else
                {
                    LCD_PutChar((uint8_t)game.ground[i]);
                }
            }
        }

        // 3. 精確延遲至下一個 380ms 週期 (完全不耗 CPU)
        vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(g_game_speed_ms));
    }
}
void Task_CLI(void *argument)
{
    char cmd[UART_RX_BUF_SIZE];

    for (;;)
    {
        if (xQueueReceive(xCLIQueue, cmd, portMAX_DELAY) == pdPASS)
        {
            cmd[strcspn(cmd, "\r\n")] = '\0';

            if (strcmp(cmd, "jump") == 0)
            {
                ButtonEvent_t evt = EVENT_JUMP;
                xQueueSend(xButtonQueue, &evt, 0);
                My_UART1_SendString("[OK] Jump!\r\n> ");
            }
            else if (strncmp(cmd, "speed ", 6) == 0)
            {
                int val = atoi(&cmd[6]);
                if (val >= 100 && val <= 1000)
                {
                    g_game_speed_ms = (uint32_t)val;
                    My_UART1_SendString("[OK] Speed updated!\r\n> ");
                }
                else
                {
                    My_UART1_SendString("[ERR] Range: 100~1000 ms\r\n> ");
                }
            }
            else if (strcmp(cmd, "status") == 0)
            {
                char buf[64];
                sprintf(buf, "Score: %d | Speed: %lu ms\r\n> ", game.score, g_game_speed_ms);
                My_UART1_SendString(buf);
            }
            else
            {
                My_UART1_SendString("Unknown command\r\n> ");
            }
        }
    }
}
/* USER CODE END 4 */

/* USER CODE BEGIN Header_StartDefaultTask */
/**
  * @brief  Function implementing the defaultTask thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_StartDefaultTask */
void StartDefaultTask(void *argument)
{
  /* USER CODE BEGIN 5 */
  /* Infinite loop */
  for(;;)
  {
    osDelay(1);
  }
  /* USER CODE END 5 */
}

/**
  * @brief  Period elapsed callback in non blocking mode
  * @note   This function is called  when TIM1 interrupt took place, inside
  * HAL_TIM_IRQHandler(). It makes a direct call to HAL_IncTick() to increment
  * a global variable "uwTick" used as application time base.
  * @param  htim : TIM handle
  * @retval None
  */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  /* USER CODE BEGIN Callback 0 */

  /* USER CODE END Callback 0 */
  if (htim->Instance == TIM1) {
    HAL_IncTick();
  }
  /* USER CODE BEGIN Callback 1 */

  /* USER CODE END Callback 1 */
}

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

#ifdef  USE_FULL_ASSERT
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
