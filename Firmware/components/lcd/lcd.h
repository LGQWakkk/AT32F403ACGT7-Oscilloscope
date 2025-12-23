#pragma once
// 20251222 Wakkk
#include <stdlib.h>
#include <string.h>
#include "system.h"
#include "st7796.h"

// LCD屏幕尺寸
#define LCD_WIDTH  320
#define LCD_HEIGHT 480
// 波形显示区域大小
#define LCD_BUFFER_WIDTH 352
#define LCD_BUFFER_HEIGHT 256 // 必须是8的倍数!
// 波形显示区域位于整个屏幕的偏移量
#define LCD_BUFFER_X_OFFSET 40
#define LCD_BUFFER_Y_OFFSET 32
// 波形显示区域BUFFER单次DMA传输字节数量
#define LCD_BUFFER_DMA_SIZE (LCD_BUFFER_WIDTH * LCD_BUFFER_HEIGHT * 2 / 8)
// 波形显示区域BUFFER单次DMA传输像素数量
#define LCD_BUFFER_DMA_PIXEL_NUM (LCD_BUFFER_WIDTH * LCD_BUFFER_HEIGHT / 8)

// 基本颜色定义
#define WHITE         	 0xFFFF
#define BLACK         	 0x0000	  
#define BLUE           	 0x001F  
#define BRED             0XF81F
#define GRED 			 0XFFE0
#define GBLUE			 0X07FF
#define RED           	 0xF800
#define MAGENTA       	 0xF81F
#define GREEN         	 0x07E0
#define CYAN          	 0x7FFF
#define YELLOW        	 0xFFE0
#define BROWN 			 0XBC40
#define BRRED 			 0XFC07
#define GRAY  			 0X8430
#define DARKBLUE      	 0X01CF
#define LIGHTBLUE      	 0X7D7C
#define GRAYBLUE       	 0X5458
#define LIGHTGREEN     	 0X841F
#define LGRAY 			 0XC618
#define LGRAYBLUE        0XA651
#define LBBLUE           0X2B12

extern __IO uint8_t lcdBitBuffer[];

void lcdClear(uint16_t color);//带颜色清屏
void lcdDrawChar(uint16_t x,uint16_t y,uint8_t num,uint16_t fc,uint16_t bc,uint8_t sizey,uint8_t mode);
void lcdSetAddress(uint16_t x1,uint16_t y1,uint16_t x2,uint16_t y2);
void lcdDrawSquare(uint16_t x,uint16_t y,uint16_t sizex,uint16_t sizey,uint16_t color);
void lcdDrawString(uint16_t x,uint16_t y,const uint8_t *p,uint16_t fc,uint16_t bc,uint8_t sizey,uint8_t mode);
void lcdDrawBmp(const unsigned char *bmp, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color, uint16_t background);
void lcdBufferDrawLine(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2);
void lcdUpdateBitBuffer(uint16_t fc);
void lcdBufferDrawPoint(uint16_t x,uint16_t y);
void lcdBufferMemoryClear(void);
void lcdBufferDrawGrid(uint8_t cellSizeX, uint8_t cellSizeY, uint8_t interval);
void calcCenter(uint16_t bx, uint16_t by, uint16_t bw, uint16_t bh, uint16_t w, uint16_t h, uint16_t *cx, uint16_t *cy);
void dmaTransfer(void);
