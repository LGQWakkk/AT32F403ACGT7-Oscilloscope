#include "lcd.h"
#include "lcdfont.h"
// 20251222 Wakkk
extern uint16_t lcdWidth; 	// 当前显示模式宽度
extern uint16_t lcdHeight; 	// 当前显示模式高度

// LCD显示屏区域: 480x320
// LCD SPI DMA发送缓冲区 将显示区域分为8次传输 每次传输40行 480x40 = 19200像素 = 38400字节
#define DISPLAY_DMA_BUFFER_SIZE 38400 // 37.5KB
__IO uint8_t spiTxDmaBuffer[DISPLAY_DMA_BUFFER_SIZE]; 
__IO uint8_t lcdBitBuffer[LCD_BUFFER_DMA_PIXEL_NUM];
uint32_t spiTxDmaLen;

// 启动DMA单次传输 并且阻塞等待传输完毕
void dmaTransfer(void)
{
    LCD_CS_RESET();
    wk_dma_channel_config(DMA1_CHANNEL1, 
                        (uint32_t)&LCD_SPI->dt, 
                        (uint32_t)spiTxDmaBuffer, 
                        spiTxDmaLen);
    dma_channel_enable(DMA1_CHANNEL1, TRUE);
    while(dma_flag_get(DMA1_FDT1_FLAG) == RESET); // 等待DMA传输完成
    while(spi_i2s_flag_get(LCD_SPI, SPI_I2S_BF_FLAG) != RESET); // 等待SPI空闲
    LCD_CS_SET();
	dma_channel_enable(DMA1_CHANNEL1, FALSE);
}

// SPI DMA清屏
void lcdClear(uint16_t color)
{
	spiTxDmaLen = 2 * lcdWidth; // 每次DMA传输一行
	lcdSetAddress(0, 0, lcdWidth-1, lcdHeight-1);
	for(uint16_t j=0; j<2*lcdWidth;){		
		spiTxDmaBuffer[j] = color>>8;
		spiTxDmaBuffer[j+1] = color;
		j += 2;
	}
	for(uint16_t i = 0; i<lcdHeight; i++){		
		dmaTransfer(); // 传输每一行
	}
}

// LCD显示单个字符 DMA传输方式(效率实际上并不是最高)
// x,y: 显示坐标
// num: 要显示的字符
// fc: 字的颜色
// bc: 字的背景色
// sizey: 字号
// mode: 0非叠加模式  1叠加模式
void lcdDrawChar(uint16_t x, uint16_t y, uint8_t num, uint16_t fc, uint16_t bc, uint8_t sizey, uint8_t mode)  
{
	uint8_t temp, sizex, t, m=0;
	uint16_t i, TypefaceNum; // 一个字符所占字节大小
	uint16_t x0=x;
	sizex=sizey/2;
	TypefaceNum=(sizex/8+((sizex%8)?1:0))*sizey;
	spiTxDmaLen=2*sizex;
	num=num-' '; // 得到偏移后的值
	lcdSetAddress(x,y,x+sizex-1,y+sizey-1); // 设置光标位置 	
	for(i=0;i<TypefaceNum;i++){ // 遍历这个字符的每一个字节
		if(sizey==12)temp=ascii_1206[num][i]; // 调用6x12字体
		else if(sizey==16)temp=ascii_1608[num][i]; // 调用8x16字体
		else if(sizey==24)temp=ascii_2412[num][i]; // 调用12x24字体
		else if(sizey==32)temp=ascii_3216[num][i]; // 调用16x32字体
		else return;
		for(t=0; t<8; t++){ // 每个字节中每一个bit(字体像素点)
			if(!mode){ // 非叠加模式
				if(temp&(0x01<<t)){
					spiTxDmaBuffer[2*m] = fc>>8;
					spiTxDmaBuffer[2*m+1] = fc;
				}else{
					spiTxDmaBuffer[2*m] = bc>>8;
					spiTxDmaBuffer[2*m+1] = bc;
				}
				m++;
				if( m % sizex == 0 ){ // 理论上当前行读取完毕 后续数据为空白数据(例如06 12字体等)   
					dmaTransfer(); // 传输当前行
					m=0;
					break;
				}
			}else{ // 叠加模式
				if(temp&(0x01<<t))lcdDrawSquare(x,y,1,1,fc); // 画一个点
				x++;
				if((x-x0)==sizex){	
					x=x0;
					y++;
					break;
				}
			}
		}
	}
}

// 绘制填充矩形 并直接启动DMA发送
void lcdDrawSquare(uint16_t x, uint16_t y, uint16_t sizex, uint16_t sizey, uint16_t color)	
{
	spiTxDmaLen = 2*sizex; // 更新DMA传输长度
	lcdSetAddress(x,y,x+sizex-1,y+sizey-1);
	for(int j=0;j<sizey;j++){
		for(int i=0;i<sizex;i++){
			spiTxDmaBuffer[2*i] = color>>8;
			spiTxDmaBuffer[2*i+1] = color;				
		}
		dmaTransfer();		
	}
}		

// 显示字符串
// x,y: 显示坐标
// *p: 要显示的字符串
// fc: 字的颜色
// bc: 字的背景色
// sizey: 字号
// mode: 0非叠加模式  1叠加模式
void lcdDrawString(uint16_t x, uint16_t y, const uint8_t *p, uint16_t fc, uint16_t bc, uint8_t sizey, uint8_t mode)
{         
	while(*p!='\0'){       
		lcdDrawChar(x,y,*p,fc,bc,sizey,mode);
		x+=sizey/2;
		p++;
	}  
}

// 绘制BMP图像
// 要求图像宽度必须为8的倍数
void lcdDrawBmp(const unsigned char *bmp, 
	uint16_t x, uint16_t y, uint16_t w, uint16_t h, 
	uint16_t color, uint16_t background
)
{
	uint16_t m=0;
	lcdSetAddress(x, y, x+w-1, y+h-1); // 设置光标位置
	spiTxDmaLen = 2 * w * h; // DMA传输长度
	for(uint16_t i=0; i<h; i++){ // 遍历每一行
		for(uint16_t b=0; b<w/8; b++){
			for(uint16_t j=0; j<8; j++){ // 遍历每个bit
				if((bmp[i*w/8+b] >> (7-j))&0x01){ // Bit1
					spiTxDmaBuffer[2*m] = color>>8;
					spiTxDmaBuffer[2*m+1] = color;
				}else{ // Bit0
					spiTxDmaBuffer[2*m] = background>>8;
					spiTxDmaBuffer[2*m+1] = background;
				}
				m++;
			}
		}
	}
	dmaTransfer(); // 启动DMA传输
}

void lcdBufferDrawLine(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2)
{
	uint16_t t;
	int xerr=0,yerr=0,delta_x,delta_y,distance;
	int incx,incy,uRow,uCol;

	delta_x=x2-x1; // 计算坐标增量 
	delta_y=y2-y1;
	uRow=x1;
	uCol=y1;
	if(delta_x>0)incx=1; // 设置单步方向 
	else if(delta_x==0)incx=0; // 垂直线 
	else {incx=-1;delta_x=-delta_x;}
	if(delta_y>0)incy=1;
	else if(delta_y==0)incy=0; // 水平线 
	else{incy=-1;delta_y=-delta_y;}
	if( delta_x>delta_y)distance=delta_x; // 选取基本增量坐标轴 
	else distance=delta_y;
	for(t=0; t<=distance+1; t++){ // 画线输出
		lcdBufferDrawPoint(uRow, uCol); // 画点 
		xerr += delta_x;
		yerr += delta_y;
		if(xerr>distance){
			xerr-=distance;
			uRow+=incx;
		}
		if(yerr>distance){
			yerr-=distance;
			uCol+=incy;
		}
	}
}

// 将单值缓冲区数据转换为颜色数据并使用DMA发送
// 将整个缓冲区分为8次发送 所以缓冲区的高度必须是8的倍数
void lcdUpdateBitBuffer(uint16_t fc)
{
	spiTxDmaLen = LCD_BUFFER_DMA_SIZE; // 30000Bytes 15000Pixels
	// 设置波形显示区域
	lcdSetAddress(
		LCD_BUFFER_X_OFFSET, LCD_BUFFER_Y_OFFSET, 
		(LCD_BUFFER_WIDTH-1) + LCD_BUFFER_X_OFFSET, (LCD_BUFFER_HEIGHT-1) + LCD_BUFFER_Y_OFFSET);

	for(uint8_t i=0; i<8; i++){ // 将显示区域分8次DMA传输
		for(uint16_t j=0; j<LCD_BUFFER_DMA_PIXEL_NUM; j++){ // 遍历所有要单次传输的像素
			if(((lcdBitBuffer[(j+LCD_BUFFER_DMA_PIXEL_NUM*i)/8]>>((j+LCD_BUFFER_DMA_PIXEL_NUM*i)%8))&0x01)==1){
				spiTxDmaBuffer[2*j] = fc>>8;
				spiTxDmaBuffer[2*j+1] = fc;
			}else{
				spiTxDmaBuffer[2*j] = 0;
				spiTxDmaBuffer[2*j+1] = 0;
			}
		}
		dmaTransfer();
	}
}

// 在单值缓冲区上绘制一个点 注意坐标系为显示区域内部坐标系
void lcdBufferDrawPoint(uint16_t x, uint16_t y)
{
	if(x>=LCD_BUFFER_WIDTH || y>=LCD_BUFFER_HEIGHT)return; // 超出显示区域则忽略
	lcdBitBuffer[(x+y*LCD_BUFFER_WIDTH)/8] |= 
		0X01<<((x+y*LCD_BUFFER_WIDTH)%8);
}

// 复位单值缓冲区
void lcdBufferMemoryClear(void)
{
	memset(lcdBitBuffer, 0, sizeof(lcdBitBuffer));
}

// 绘制波形显示区域虚线网格
void lcdBufferDrawGrid(uint8_t cellSizeX, uint8_t cellSizeY, uint8_t interval)
{
	uint16_t xCell = LCD_BUFFER_WIDTH / cellSizeX + 1; // X轴网格单元数量
	uint16_t yCell = LCD_BUFFER_HEIGHT / cellSizeY + 1; // Y轴网格单元数量
	for(uint8_t i=0; i<yCell; i++){ // 绘制X轴网格线
		for(uint16_t x=0; x<xCell*cellSizeX; x+=interval+1)lcdBufferDrawPoint(x, i*cellSizeY);
	}
	for(uint8_t j=0; j<xCell; j++){ // 绘制Y轴网格线
		for(uint16_t y=0; y<yCell*cellSizeY; y+=interval+1)lcdBufferDrawPoint(j*cellSizeX, y);
	}
	// 绘制边框线
	for(uint16_t x=0; x<LCD_BUFFER_WIDTH; x++){
		lcdBufferDrawPoint(x, 0);
		lcdBufferDrawPoint(x, LCD_BUFFER_HEIGHT-1);
	}
	for(uint16_t y=0; y<LCD_BUFFER_HEIGHT; y++){
		lcdBufferDrawPoint(0, y);
		lcdBufferDrawPoint(LCD_BUFFER_WIDTH-1, y);
	}
}

// 计算居中放置坐标
// bx, by: 要居中边界的左上角坐标
// bw, bh: 要居中边界的宽高
// w, h: 要居中放置的宽高
// cx, cy: 居中放置的左上角坐标(输出)
void calcCenter(uint16_t bx, uint16_t by, uint16_t bw, uint16_t bh,
	uint16_t w, uint16_t h, uint16_t *cx, uint16_t *cy)
{
	// 显示区域中心坐标
	uint16_t centerX = bx + bw/2;
	uint16_t centerY = by + bh/2;
	*cx = centerX - w/2;
	*cy = centerY - h/2;
}
