#include "my_lcd1602.h"
#include <string.h>

// HD44780 控制腳位遮罩 (對應 PCF8574 輸出)
#define LCD_PIN_RS (1 << 0)
#define LCD_PIN_RW (1 << 1)
#define LCD_PIN_EN (1 << 2)
#define LCD_PIN_BL (1 << 3)

// 發送 4-bit 與致能脈波
static void LCD_Write4Bits(LCD1602_Handle_t *dev, uint8_t nibble, uint8_t rs) {
    uint8_t data = (nibble & 0xF0) | dev->backlight_val | rs;

    // Pulse E: High -> Low先不用
    uint8_t pkt[2] = { data | LCD_PIN_EN, data & ~LCD_PIN_EN };
    HAL_I2C_Master_Transmit(dev->hi2c, dev->dev_addr, pkt, 2, 10);
}

// 發送完整 1 Byte (拆成高/低 4 位元)
static void LCD_Send(LCD1602_Handle_t *dev, uint8_t val, uint8_t rs) {
    LCD_Write4Bits(dev, val & 0xF0, rs);
    LCD_Write4Bits(dev, (val << 4) & 0xF0, rs);
}

static inline void LCD_WriteCmd(LCD1602_Handle_t *dev, uint8_t cmd) {
    LCD_Send(dev, cmd, 0);
}

static inline void LCD_WriteData(LCD1602_Handle_t *dev, uint8_t data) {
    LCD_Send(dev, data, LCD_PIN_RS);
}

// 初始化時序 (標準 4-bit 握手程序)
bool LCD1602_Init(LCD1602_Handle_t *dev, I2C_HandleTypeDef *hi2c, uint8_t dev_addr) {
    dev->hi2c = hi2c;
    dev->dev_addr = dev_addr << 1;
    dev->backlight_val = LCD_PIN_BL;

    if (HAL_I2C_IsDeviceReady(dev->hi2c, dev->dev_addr, 2, 50) != HAL_OK) {
        return false; // 硬體未就緒或位址錯誤
    }

    HAL_Delay(50); // 上電等待時間 > 40ms

    // 依照 HD44780 手冊切換至 4-bit 模式的特殊喚醒序列
    LCD_Write4Bits(dev, 0x30, 0);
    HAL_Delay(5);
    LCD_Write4Bits(dev, 0x30, 0);
    HAL_Delay(1);
    LCD_Write4Bits(dev, 0x30, 0);
    HAL_Delay(1);
    LCD_Write4Bits(dev, 0x20, 0); // 切換至 4-bit
    HAL_Delay(1);

    // 正式功能設定
    LCD_WriteCmd(dev, 0x28); // 4-bit 模式, 2 行顯示, 5x8 點陣
    LCD_WriteCmd(dev, 0x08); // 關閉顯示
    LCD1602_Clear(dev);      // 清空螢幕
    LCD_WriteCmd(dev, 0x06); // 寫入後游標右移
    LCD_WriteCmd(dev, 0x0C); // 開啟顯示，關閉游標閃爍

    return true;
}

void LCD1602_Clear(LCD1602_Handle_t *dev) {//文字游標移動到左上角
    LCD_WriteCmd(dev, 0x01);
    HAL_Delay(2); // Clear 指令需要較長的執行時間 (~1.52ms)
}

void LCD1602_SetCursor(LCD1602_Handle_t *dev, uint8_t col, uint8_t row) {
    uint8_t row_offsets[] = { 0x00, 0x40 };
    if (row >= LCD_ROWS) row = LCD_ROWS - 1;
    LCD_WriteCmd(dev, 0x80 | (col + row_offsets[row]));
}

void LCD1602_Print(LCD1602_Handle_t *dev, const char *str) {
    while (*str) {
        LCD_WriteData(dev, (uint8_t)*str++);
    }
}

// 寫入自訂字元至 CGRAM (location: 0 ~ 7)
void LCD1602_CreateCustomChar(LCD1602_Handle_t *dev, uint8_t location, const uint8_t char_map[8]) {
    location &= 0x07; // 限制在 0~7
    LCD_WriteCmd(dev, 0x40 | (location << 3));
    for (int i = 0; i < 8; i++) {
        LCD_WriteData(dev, char_map[i]);
    }
}

// 局部渲染：只傳輸前後兩幀有差異的字元，大幅減低 I2C 負載
void LCD1602_RenderBuffer(LCD1602_Handle_t *dev, const char current[LCD_ROWS][LCD_COLS], const char previous[LCD_ROWS][LCD_COLS]) {
    for (uint8_t r = 0; r < LCD_ROWS; r++) {
        for (uint8_t c = 0; c < LCD_COLS; c++) {
            if (current[r][c] != previous[r][c]) {
                LCD1602_SetCursor(dev, c, r);
                LCD_WriteData(dev, (uint8_t)current[r][c]);
            }
        }
    }
}

void LCD1602_WriteChar(LCD1602_Handle_t *dev, uint8_t ch) {
    LCD_WriteData(dev, ch);
}