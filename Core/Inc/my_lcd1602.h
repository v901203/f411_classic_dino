#ifndef MY_LCD1602_H
#define MY_LCD1602_H

#include "stm32f4xx_hal.h"
#include <stdint.h>
#include <stdbool.h>

#define LCD_COLS 16
#define LCD_ROWS 2

typedef struct {
    I2C_HandleTypeDef *hi2c;
    uint8_t dev_addr;      // 7-bit 位址左移後的 8-bit 位址 (例如 0x27 << 1 = 0x4E)
    uint8_t backlight_val; // 0x08 為開啟，0x00 為關閉
} LCD1602_Handle_t;

// 基礎生命週期與控制
bool LCD1602_Init(LCD1602_Handle_t *dev, I2C_HandleTypeDef *hi2c, uint8_t dev_addr);
void LCD1602_Clear(LCD1602_Handle_t *dev);
void LCD1602_SetCursor(LCD1602_Handle_t *dev, uint8_t col, uint8_t row);
void LCD1602_Print(LCD1602_Handle_t *dev, const char *str);

// 遊戲關鍵亮點：寫入自訂字元 (CGRAM)
void LCD1602_CreateCustomChar(LCD1602_Handle_t *dev, uint8_t location, const uint8_t char_map[8]);

// 遊戲關鍵亮點：高效率 Frame Buffer 局部刷新
void LCD1602_RenderBuffer(LCD1602_Handle_t *dev, const char current[LCD_ROWS][LCD_COLS], const char previous[LCD_ROWS][LCD_COLS]);
void LCD1602_WriteChar(LCD1602_Handle_t *dev, uint8_t ch);
#endif