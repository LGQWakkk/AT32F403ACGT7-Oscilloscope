#include "st7796.h"
// 20251222 Wakkk

// 20251212 3.5寸ST7796显示屏带触摸
// 该LCD SPI配置说明:
// SPI_CPOL_High 时钟极性高
// SPI_CPHA_2Edge 第二个边沿采样
uint8_t  lcdDirection; 	// 当前显示模式方向
uint16_t lcdWidth; 		// 当前显示模式宽度
uint16_t lcdHeight; 	// 当前显示模式高度
uint8_t  xOffset; 		// 当前显示模式X偏移
uint8_t  yOffset; 		// 当前显示模式Y偏移

// SPI阻塞发送接收数据
static void spiReadWriteBufPolled(const uint8_t *txData, uint8_t *rxData, int len)
{
    uint8_t b;
    while(len--){
        b = txData ? *(txData++) : 0xFF; // 若存在有效发送数据 则发送数据 否则填充0xFF
        while(spi_i2s_flag_get(LCD_SPI, SPI_I2S_TDBE_FLAG) == RESET); // 等待发送空
        spi_i2s_data_transmit(LCD_SPI, b); // 发送数据
        while(spi_i2s_flag_get(LCD_SPI, SPI_I2S_RDBF_FLAG) == RESET); // 等待接收满
        b = (uint8_t)spi_i2s_data_receive(LCD_SPI); // 接收数据
        if(rxData){
            *(rxData++) = b; // 若存在有效接收数据 则接收数据 否则不接收
        }
    }
}

// LCD写入8bit数据
void lcdWriteDataU8(uint8_t dat)
{
	spiReadWriteBufPolled(&dat, NULL, 1);
}

// LCD写入16bit数据
void lcdWriteDataU16(uint16_t dat)
{
	static uint8_t txData[2];
	txData[0] = (uint8_t)(dat>>8);
	txData[1] = (uint8_t)dat;
	spiReadWriteBufPolled(txData, NULL, 2);
}

// LCD写入指令
void lcdWriteReg(uint8_t dat)
{
	LCD_DC_RESET();         // 切换为指令写入模式
	lcdWriteDataU8(dat);    // 写入指令
	LCD_DC_SET();           // 切换回数据写入模式
}

// LCD设置显示方向
void lcdSetDirection(uint8_t direction)
{
    lcdDirection = direction; // 保存方向配置
    LCD_CS_RESET();
	switch(lcdDirection){
		case 0:
            lcdWidth = LCD_WIDTH;
            lcdHeight = LCD_HEIGHT;
            LCD_DC_RESET();
            lcdWriteDataU8(0x36);
            LCD_DC_SET();
            lcdWriteDataU8((1<<3)|(1<<6));
		break;
		case 1:
            lcdWidth = LCD_HEIGHT;
            lcdHeight = LCD_WIDTH;
            LCD_DC_RESET();
            lcdWriteDataU8(0x36);
            LCD_DC_SET();
            lcdWriteDataU8((1<<3)|(1<<5));
		break;
		case 2:
            lcdWidth = LCD_WIDTH;
            lcdHeight = LCD_HEIGHT;
            LCD_DC_RESET();
            lcdWriteDataU8(0x36);
            LCD_DC_SET();
            lcdWriteDataU8((1<<3)|(1<<7));
		break;
		case 3:
            lcdWidth = LCD_HEIGHT;
            lcdHeight = LCD_WIDTH;
            LCD_DC_RESET();
            lcdWriteDataU8(0x36);
            LCD_DC_SET();
            lcdWriteDataU8((1<<3)|(1<<7)|(1<<6)|(1<<5));
		break;
		default:break;
	}
    LCD_CS_SET();
}

// LCD设置写入坐标
void lcdSetAddress(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2)
{
	LCD_CS_RESET();
	lcdWriteReg(0x2a);
	lcdWriteDataU16(x1+xOffset);
	lcdWriteDataU16(x2+xOffset);
	lcdWriteReg(0x2b);
	lcdWriteDataU16(y1+yOffset);
	lcdWriteDataU16(y2+yOffset);
	lcdWriteReg(0x2c);
	LCD_CS_SET();
}

// LCD初始化
void lcdInit(void)
{
    // 硬件复位
	LCD_RES_RESET();
	wk_delay_ms(100);
	LCD_RES_SET();
	wk_delay_ms(100);

    LCD_CS_RESET();
///////////////////////////////////////////////////////////////////////////////////////////
    lcdWriteReg(0x11);
	wk_delay_ms(120);
	lcdWriteReg(0x36);
	lcdWriteDataU8(0x48);
	lcdWriteReg(0x3A);
	lcdWriteDataU8(0x55);
	lcdWriteReg(0xF0);
	lcdWriteDataU8(0xC3);
	lcdWriteReg(0xF0);
	lcdWriteDataU8(0x96);
	lcdWriteReg(0xB4);
	lcdWriteDataU8(0x02);
	lcdWriteReg(0xB7);
	lcdWriteDataU8(0xC6);
	lcdWriteReg(0xC0);
	lcdWriteDataU8(0xC0);
	lcdWriteDataU8(0x00);
	lcdWriteReg(0xC1);
	lcdWriteDataU8(0x13);
	lcdWriteReg(0xC2);
	lcdWriteDataU8(0xA7);
	lcdWriteReg(0xC5);
	lcdWriteDataU8(0x21);
	lcdWriteReg(0xE8);
	lcdWriteDataU8(0x40);
	lcdWriteDataU8(0x8A);
	lcdWriteDataU8(0x1B);
	lcdWriteDataU8(0x1B);
	lcdWriteDataU8(0x23);
	lcdWriteDataU8(0x0A);
	lcdWriteDataU8(0xAC);
	lcdWriteDataU8(0x33);
	lcdWriteReg(0xE0);
	lcdWriteDataU8(0xD2);
	lcdWriteDataU8(0x05);
	lcdWriteDataU8(0x08);
	lcdWriteDataU8(0x06);
	lcdWriteDataU8(0x05);
	lcdWriteDataU8(0x02);
	lcdWriteDataU8(0x2A);
	lcdWriteDataU8(0x44);
	lcdWriteDataU8(0x46);
	lcdWriteDataU8(0x39);
	lcdWriteDataU8(0x15);
	lcdWriteDataU8(0x15);
	lcdWriteDataU8(0x2D);
	lcdWriteDataU8(0x32);
	lcdWriteReg(0xE1);  
	lcdWriteDataU8(0x96);
	lcdWriteDataU8(0x08);
	lcdWriteDataU8(0x0C);
	lcdWriteDataU8(0x09);
	lcdWriteDataU8(0x09);
	lcdWriteDataU8(0x25);
	lcdWriteDataU8(0x2E);
	lcdWriteDataU8(0x43);
	lcdWriteDataU8(0x42);
	lcdWriteDataU8(0x35);
	lcdWriteDataU8(0x11);
	lcdWriteDataU8(0x11);
	lcdWriteDataU8(0x28);
	lcdWriteDataU8(0x2E);
	lcdWriteReg(0xF0);  
	lcdWriteDataU8(0x3C);
	lcdWriteReg(0xF0);  
	lcdWriteDataU8(0x69);  
	wk_delay_ms(120); 
	lcdWriteReg(0x21);
	lcdWriteReg(0x29);
///////////////////////////////////////////////////////////////////////////////////////////
	LCD_CS_SET();	

    lcdSetDirection(3); // 设置显示方向 0-3
}
