# STM32F411 LCD1602 Dino Game

以 STM32F411 和 I2C LCD1602 製作的小恐龍跑酷遊戲。按下開發板的 PA0 按鍵，讓恐龍跳過仙人掌。撞上障礙物後，再按一次即可重新開始。

## 遊玩演示

https://github.com/user-attachments/assets/c7a83df0-6997-4cd7-a62a-435f273eaf27

[在 GitHub Issue #1 觀看](https://github.com/v901203/f411_classic_dino/issues/1) · [下載原始影片（MP4）](204bb646-42ad-44c9-8921-f4fc05a3f862.mp4)

## 功能

- 透過 PCF8574 I2C 背板驅動 HD44780 相容的 16×2 LCD。
- 使用 LCD CGRAM 自訂恐龍跑步動畫、跳躍姿勢和仙人掌。
- LCD 上排顯示跳躍中的恐龍與分數，下排顯示地面與移動中的障礙物。

## 硬體連接

| 元件 | STM32F411 腳位 | 備註 |
| --- | --- | --- |
| LCD SCL | PB6 | I2C1_SCL |
| LCD SDA | PB7 | I2C1_SDA |
| LCD VCC / GND | 依 LCD 背板規格供電 / GND | STM32 與 LCD 必須共地 |
| 跳躍按鍵 | PA0 | 偵測按下時的上升緣 |

LCD 的 I2C 7-bit 位址預設為 `0x27`，可修改 [Core/Src/main.c](Core/Src/main.c) 中的 `LCD1602_Init()` 參數。若只有背光、看不到文字，可調整 I2C 背板上的對比度旋鈕。

## 建置與燒錄

1. 在 STM32CubeIDE 將儲存庫目錄匯入為既有專案。
2. 確認目標 MCU 與開發板相符，按 **Build**。
3. 連接開發板的除錯介面，使用 **Run** 或 **Debug** 燒錄。
4. 接上 LCD，重設開發板後即可遊玩。

## 專案結構

| 路徑 | 內容 |
| --- | --- |
| [Core/Src/main.c](Core/Src/main.c) | 遊戲邏輯與週邊初始化 |
| [Core/Inc/my_lcd1602.h](Core/Inc/my_lcd1602.h) | LCD 驅動介面 |
| [Core/Src/my_lcd1602.c](Core/Src/my_lcd1602.c) | PCF8574 / HD44780 LCD 驅動 |
| [Drivers/](Drivers/) | STM32 HAL 與 CMSIS |
| [Middlewares/](Middlewares/) | FreeRTOS 與 CMSIS-RTOS v2 |
| [dino.ioc](dino.ioc) | STM32CubeMX 設定 |

## FreeRTOS 與 UART 操作

韌體使用 FreeRTOS，將按鍵、遊戲更新與 UART 指令分成三個任務。USART1 使用 PA9（TX）、PA10（RX），設定為 115200 baud、8N1。

| 指令 | 說明 |
| --- | --- |
| `jump` | 跳躍，或在遊戲結束後重新開始 |
| `speed <ms>` | 設定遊戲更新間隔，範圍為 100–1000 ms，預設 380 ms |
| `status` | 查詢目前分數與更新間隔 |
