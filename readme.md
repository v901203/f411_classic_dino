# STM32 I2C 1602 LCD Driver & Chrome Dino Game

基於 **STM32F411** 微控制器與 **PCF8574 I2C 擴充模組** 開發的 HD44780 1602 液晶顯示驅動庫，並在上層架構中實作非同步狀態機驅動的經典 **Chrome Dino（小恐龍跳躍跑酷）** 嵌入式遊戲。



<video src="https://github.com/user-attachments/assets/5e341c70-6e69-428a-950c-7182bf9cabb9" controls width="600"></video>


---

## 專案亮點 (Key Features)

* **模組化驅動設計**：封裝 PCF8574 的 4-bit 並列傳輸協定與致能脈波控制，提供乾淨、解耦的硬體控制介面 (`my_lcd1602.h/c`)。
* **CGRAM 自訂點陣字元**：充分運用 HD44780 內建 8 組自訂字元空間，自製跑動雙腳動畫、跳躍姿態以及高對比實心仙人掌路障。
* **零延遲非同步事件循環 (Non-blocking Game Loop)**：
  * 捨棄傳統阻塞式 `HAL_Delay`，採用 `HAL_GetTick()` 實現 380ms 遊戲節拍排程。
  * 邊緣觸發（Rising Edge）按鍵偵測獨立於渲染週期，按鍵響應零延遲。
* **連續寫入防撕裂渲染**：
  * 廢棄頻繁呼叫 `SetCursor` 的低效渲染方式。
  * 善用 HD44780 寫入後游標自動右移特性（Auto-increment），每行僅定位一次游標後進行連續傳輸，大幅縮減 I2C 通訊開銷並徹底解決液晶殘影與閃爍問題。

---

## 硬體連接配置 (Hardware Pinout)

| 1602 LCD (PCF8574 背板) | STM32F411 開發板腳位 | 說明 |
| :--- | :--- | :--- |
| **VCC** | **5V / VIN** | 務必接 5V，若接 3.3V 會導致液晶對比度不足 |
| **GND** | **GND** | 系統共地 |
| **SCL** | **PB6** | I2C1 時脈線 (I2C1_SCL) |
| **SDA** | **PB7** | I2C1 資料線 (I2C1_SDA) |
| **User Button** | **PA0** | 板載藍色按鍵（上升緣觸發跳躍與重新開始） |
| **Status LED (綠)** | **PD12** | I2C 握手與初始化成功指示燈 |
| **Error LED (紅)** | **PD14** | I2C 握手失敗（無 ACK）指示燈 |

> **注意**：初次通電若只看見背光未見文字，請微調 PCF8574 背面藍色電位器的十字旋鈕至清晰對比度。

---

## 遊戲架構設計 (Game Architecture)

遊戲將 1602 LCD 的兩行分別對應空間座標：
* **Row 0（空中）**：小恐龍滯空位置、右上角即時累計分數（4 位數）。
* **Row 1（地面）**：小恐龍奔跑位置、向左平移滾動的障礙物跑道。

```text
+----------------+
|  [Dino]   0042 | <- Row 0: 空中跳躍 / 分數顯示
| [Run]   [🌵]   | <- Row 1: 地面奔跑 / 仙人掌滾動
+----------------+
 0123456789ABCDEF
```

### 自訂點陣字元分配 (CGRAM 0~3)

| Index | 名稱 | 說明 |
| :---: | :--- | :--- |
| `0` | `DINO_RUN1` | 小恐龍跑姿 A（左腳著地） |
| `1` | `DINO_RUN2` | 小恐龍跑姿 B（右腳著地，與 A 交替產生步態動畫） |
| `2` | `DINO_JUMP` | 小恐龍滯空姿態（雙腳收起） |
| `3` | `CACTUS` | 實心加黑障礙物（高像素覆蓋率提升動態辨識度） |

---

## 快速使用範例 (Quick Start)

### 1. 驅動初始化與自訂字元載入
```c
#include "my_lcd1602.h"

LCD1602_Handle_t lcd;

// 初始化 I2C LCD (PCF8574 預設 7-bit 位址多為 0x27 或 0x3F)
if (LCD1602_Init(&lcd, &hi2c1, 0x27)) {
    // 註冊自訂點陣字元至 CGRAM
    LCD1602_CreateCustomChar(&lcd, 0, DINO_RUN1);
    LCD1602_CreateCustomChar(&lcd, 1, DINO_RUN2);
    LCD1602_CreateCustomChar(&lcd, 2, DINO_JUMP);
    LCD1602_CreateCustomChar(&lcd, 3, CACTUS);
}
```

### 2. 輸出文字與自訂字元
```c
// 輸出常規字串
LCD1602_SetCursor(&lcd, 0, 0);
LCD1602_Print(&lcd, "Score: ");

// 輸出自訂字元 (以 CGRAM Index 0 為例)
LCD1602_WriteChar(&lcd, 0);
```

---

## 專案檔案結構 (Project Structure)

```text
├── Core
│   ├── Inc
│   │   ├── main.h
│   │   └── my_lcd1602.h        # LCD 驅動對外介面宣告
│   └── Src
│       ├── main.c              # 遊戲主狀態機與事件排程
│       ├── my_lcd1602.c        # PCF8574 / HD44780 協定實作
│       └── stm32f4xx_it.c
├── Drivers                     # STM32 HAL Driver & CMSIS
├── .gitignore                  # Git 忽略編譯暫存檔
└── README.md
```

---

## 開發與測試環境 (Environment)

* **微控制器**：STM32F411CEU6 (WeAct BlackPill) / STM32F4-Discovery
* **開發工具**：STM32CubeIDE (Version 1.13.0+)
* **韌體庫**：STM32Cube FW_F4 V1.28.0+
* **編譯工具鏈**：GNU Arm Embedded Toolchain (`arm-none-eabi-gcc`)
* **通訊頻率**：I2C1 Standard Mode (100 kHz)