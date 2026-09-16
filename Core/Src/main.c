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

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "my_lcd1602.h"
#include <stdbool.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

typedef enum {
    DINO_AIR = 0,   // Á©∫‰∏≠ (Row 0)
    DINO_GROUND = 1 // ?ú∞?ù¢ (Row 1)
} DinoPos_t;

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

/* USER CODE BEGIN PV */
LCD1602_Handle_t lcd;
DinoGame_t game;

// 4 Áµ? 5x8 ÈªûÈô£Â≠óÂ?ÉÂ?ñÂΩ¢
const uint8_t DINO_RUN1[8] = {
    0b00111, 0b00101, 0b00111, 0b10110,
    0b11111, 0b01110, 0b01010, 0b01000
};

const uint8_t DINO_RUN2[8] = {
    0b00111, 0b00101, 0b00111, 0b10110,
    0b11111, 0b01110, 0b01010, 0b00010
};

const uint8_t DINO_JUMP[8] = {
    0b00111, 0b00101, 0b00111, 0b10110,
    0b11111, 0b01110, 0b10001, 0b00000
};

// ??†Á?óÁ?à‰?ô‰∫∫??åÔ?ö‰∏ªÂπ? 3 ??èÁ?†ÂØ¨?ÅÂÖ©?Å¥??öÂØ¶??ãË?Ç„?ÅÂØ¶ÂøÉÂ?ïÈÉ®
const uint8_t CACTUS[8] = {
    0b00100, //     ???
    0b00100, //     ???
    0b10101, // ???   ???   ???
    0b11111, // ??†‚?†‚?†‚?†‚?†‚?†‚??
    0b00111, //     ??†‚?†‚??
    0b00100, //     ???
    0b01110, //  ??†‚?†‚?†‚??
    0b01110  //  ??†‚?†‚?†‚?? (??†Â?öÂú∞?ü∫)
};
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_I2C1_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
/* USER CODE BEGIN 0 */
// Ëº∏Âá∫?ñÆ‰∏?Â≠óÂ?ÉËá≥ 1602 (?îØ?è¥?á™Ë®ÇÂ?óÂ?? 0~7 ??á‰??à¨ ASCII)
void LCD_PutChar(uint8_t c) {
    LCD1602_WriteChar(&lcd, c);
}

// ?ÅµÊ∏? PA0 ??âÈ?ïÊ?â‰?ãÁû¨??? (Rising Edge)
bool IsJumpPressed(void) {
    static uint8_t last_state = GPIO_PIN_RESET;
    uint8_t current_state = HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_0);

    if (current_state == GPIO_PIN_SET && last_state == GPIO_PIN_RESET) {
        last_state = current_state;
        return true;
    }
    last_state = current_state;
    return false;
}

// ??çÁΩÆ??äÊà≤Ë≥áÊ??
void Game_Reset(void) {
    game.pos = DINO_GROUND;
    game.jump_ticks = 0;
    game.anim_step = 0;
    game.score = 0;
    game.is_game_over = false;
    memset(game.ground, ' ', 16);
    LCD1602_Clear(&lcd);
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
        HAL_GPIO_WritePin(GPIOD, GPIO_PIN_12, GPIO_PIN_SET); // Á∂†Á?à‰∫ÆÔºöInit ??êÂ??

        // 1. Â∞? 4 ÁµÑÈ?ûÈô£??ñÂØ´?Ö• CGRAM (‰ΩçÁΩÆ 0 ~ 3)
        LCD1602_CreateCustomChar(&lcd, 0, DINO_RUN1);
        LCD1602_CreateCustomChar(&lcd, 1, DINO_RUN2);
        LCD1602_CreateCustomChar(&lcd, 2, DINO_JUMP);
        LCD1602_CreateCustomChar(&lcd, 3, CACTUS);

        // 2. ??ùÂ?ãÂ?ñÈ?äÊà≤????ãË?áÊ?ÖÁ©∫?û¢Âπ?
        Game_Reset();
    } else {
        HAL_GPIO_WritePin(GPIOD, GPIO_PIN_14, GPIO_PIN_SET); // Á¥ÖÁ?à‰∫ÆÔºöI2C ?è°??ãÂ§±???
        while(1);
    }

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
    uint32_t last_tick = 0;
    while (1)
    {
        // 1. ?ç≥??ÇÂÅµÊ∏¨Ê?âÈçµ (?õ∂Âª∂ÈÅ≤)
        if (IsJumpPressed()) {
            if (game.is_game_over) {
                Game_Reset();
            } else if (game.pos == DINO_GROUND) {
                game.pos = DINO_AIR;
                game.jump_ticks = 3; // Á©∫‰∏≠ÊªØÁ?? 3 ?ãÈ?±Ê??
            }
        }

        // 2. ??äÊà≤ÁØ???çÊé®?? (ÊØ? 200ms ?à∑?ñ∞‰∏?Ê≠?)
        if (!game.is_game_over && (HAL_GetTick() - last_tick >= 350)) {
            last_tick = HAL_GetTick();

            // Ë∑≥Ë?çÊªØÁ©∫Ë?ïÁ??
            if (game.pos == DINO_AIR) {
                if (game.jump_ticks > 0) {
                    game.jump_ticks--;
                } else {
                    game.pos = DINO_GROUND; // ?êΩ?ú∞
                }
            }

            // ?ú∞?ù¢??ëÂ∑¶?é®Áß?
            for (int i = 0; i < 15; i++) {
                game.ground[i] = game.ground[i + 1];
            }

            // ?î¢??ü‰?ô‰∫∫??? (‰øùÊ?ÅÈ?ìÈ??)
            static uint8_t spawn_cd = 0;
            if (spawn_cd == 0 && (rand() % 4 == 0)) {
                game.ground[15] = 3; // ?á™Ë®ÇÂ?óÂ?? 3: CACTUS
                spawn_cd = 4;
            } else {
                game.ground[15] = ' ';
                if (spawn_cd > 0) spawn_cd--;
            }

            // Á¢∞Ê?ûÂà§ÂÆ?
            if (game.pos == DINO_GROUND && game.ground[1] == 3) {
                game.is_game_over = true;
                LCD1602_Clear(&lcd);
                LCD1602_SetCursor(&lcd, 3, 0);
                LCD1602_Print(&lcd, "GAME OVER!");
                LCD1602_SetCursor(&lcd, 2, 1);
                LCD1602_Print(&lcd, "Press to retry");
                continue;
            }

            game.score++;
            game.anim_step = !game.anim_step;

            // Ê∏≤Ê?ìÁ¨¨ 0 Ë°? (Á©∫‰∏≠)
            LCD1602_SetCursor(&lcd, 0, 0);
            for (int i = 0; i < 12; i++) {
                if (i == 1 && game.pos == DINO_AIR) {
                    LCD_PutChar(2); // Ë∑≥Ë?çÊ?êÈ??
                } else {
                    LCD_PutChar(' ');
                }
            }
            // ?è≥‰∏äË?íÂõ∫ÂÆöÈ°ØÁ§? 4 ‰ΩçÊï∏??ÜÊï∏
            LCD1602_SetCursor(&lcd, 12, 0);
            char score_buf[5];
            sprintf(score_buf, "%4d", game.score);
            LCD1602_Print(&lcd, score_buf);

            // Ê∏≤Ê?ìÁ¨¨ 1 Ë°? (?ú∞?ù¢)
            LCD1602_SetCursor(&lcd, 0, 1);
            for (int i = 0; i < 16; i++) {
            if (i == 1 && game.pos == DINO_GROUND) {
            	LCD_PutChar(game.anim_step ? 0 : 1); // ??êÈ?çË?èÊ≠•
                } else {
                	LCD_PutChar((uint8_t)game.ground[i]); // ‰ªô‰∫∫??åÊ?ñÁ©∫?ôΩ
                }
            }
        }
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
  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOD, GPIO_PIN_12|GPIO_PIN_14, GPIO_PIN_RESET);

  /*Configure GPIO pin : PA0 */
  GPIO_InitStruct.Pin = GPIO_PIN_0;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pins : PD12 PD14 */
  GPIO_InitStruct.Pin = GPIO_PIN_12|GPIO_PIN_14;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

/* USER CODE BEGIN MX_GPIO_Init_2 */
/* USER CODE END MX_GPIO_Init_2 */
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
