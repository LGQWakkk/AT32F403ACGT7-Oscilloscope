#pragma once
// 20251222 Wakkk
#include "system.h"

// LCD硬件像素尺寸
#define LCD_WIDTH  320
#define LCD_HEIGHT 480
// LCD SPI外设
#define LCD_SPI SPI2
// LCD相关控制引脚定义
#define LCD_RES_RESET()     gpio_bits_reset(LCD_RST_GPIO_PORT, LCD_RST_PIN)
#define LCD_RES_SET()       gpio_bits_set(LCD_RST_GPIO_PORT, LCD_RST_PIN)
#define LCD_DC_RESET()      gpio_bits_reset(LCD_DC_GPIO_PORT, LCD_DC_PIN)
#define LCD_DC_SET()        gpio_bits_set(LCD_DC_GPIO_PORT, LCD_DC_PIN)
#define LCD_CS_RESET()      gpio_bits_reset(LCD_CS_GPIO_PORT, LCD_CS_PIN)
#define LCD_CS_SET()        gpio_bits_set(LCD_CS_GPIO_PORT, LCD_CS_PIN)

void lcdWriteDataU8(uint8_t dat);
void lcdWriteDataU16(uint16_t dat);
void lcdWriteReg(uint8_t dat);
void lcdSetDirection(uint8_t direction);
void lcdSetAddress(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2);
void lcdInit(void);
