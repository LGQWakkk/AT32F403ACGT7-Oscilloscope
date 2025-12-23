#include "lcd_touch.h"
#include "serial.h"
// 20251222 Wakkk
i2c_handle_type hi2cx; 		// I2C 控制句柄
extern uint8_t workMode; 	// 当前工作模式

// I2C 总线初始化
void i2cInit(void)
{
	hi2cx.i2cx = I2Cx_PORT;
	i2c_config(&hi2cx);
}

// I2C 总线硬件初始化(这部分没有使用到图形化配置工具生成的代码)
void i2c_lowlevel_init(i2c_handle_type* hi2c)
{
	gpio_init_type gpio_initstructure;
	if(hi2c->i2cx == I2Cx_PORT){
		/* i2c periph clock enable */
		crm_periph_clock_enable(I2Cx_CLK, TRUE);
		crm_periph_clock_enable(I2Cx_SCL_GPIO_CLK, TRUE);
		crm_periph_clock_enable(I2Cx_SDA_GPIO_CLK, TRUE);
		/* gpio configuration */
		gpio_initstructure.gpio_out_type       = GPIO_OUTPUT_OPEN_DRAIN;
		gpio_initstructure.gpio_pull           = GPIO_PULL_NONE;
		gpio_initstructure.gpio_mode           = GPIO_MODE_MUX;
		gpio_initstructure.gpio_drive_strength = GPIO_DRIVE_STRENGTH_MODERATE;
		/* configure i2c pins: scl */
		gpio_initstructure.gpio_pins = I2Cx_SCL_PIN;
		gpio_init(I2Cx_SCL_GPIO_PORT, &gpio_initstructure);
		/* configure i2c pins: sda */
		gpio_initstructure.gpio_pins = I2Cx_SDA_PIN;
		gpio_init(I2Cx_SDA_GPIO_PORT, &gpio_initstructure);
		i2c_init(hi2c->i2cx, I2C_FSMODE_DUTY_2_1, I2Cx_SPEED);
		i2c_own_address1_set(hi2c->i2cx, I2C_ADDRESS_MODE_7BIT, I2Cx_ADDRESS);
	}
}

// // 寄存器读取一个字节
// static uint8_t i2cReadByte(uint8_t reg)
// {
// 	uint8_t data;
// 	i2c_memory_read(&hi2cx, I2C_MEM_ADDR_WIDIH_8, I2Cx_ADDRESS, reg, &data, 1, I2C_TIMEOUT);
// 	return data;
// }

// 寄存器读取多个字节
static void i2cReadBuf(uint8_t reg, uint8_t *buf, uint8_t len)
{
    i2c_memory_read(&hi2cx, I2C_MEM_ADDR_WIDIH_8, I2Cx_ADDRESS, reg, buf, len, I2C_TIMEOUT);
}

// 寄存器写入一个字节
static void i2cWriteByte(uint8_t reg, uint8_t data)
{
	i2c_memory_write(&hi2cx, I2C_MEM_ADDR_WIDIH_8, I2Cx_ADDRESS, reg, &data, 1, I2C_TIMEOUT);
}

// 触摸芯片FT6336初始化
bool ft6336Init(void)
{
	uint8_t temp[2];
	i2cInit();
	FT_RST_RESET();
	wk_delay_ms(10);
 	FT_RST_SET();   
	wk_delay_ms(500);
	temp[0] = 0;
	i2cWriteByte(FT_ID_G_MODE, temp[0]); // 查询模式
	i2cReadBuf(FT_ID_G_FOCALTECH_ID, &temp[0], 1); // 读取ID寄存器 判断通信是否正常
	if(temp[0]!=0x11){
		return false;
	}
	i2cReadBuf(FT_ID_G_CIPHER_MID,&temp[0],2);
	if(temp[0]!=0x26){
		return false;
	}
	if((temp[1]!=0x00)&&(temp[1]!=0x01)&&(temp[1]!=0x02)){
		return false;
	}
	i2cReadBuf(FT_ID_G_CIPHER_HIGH,&temp[0],1);
	if(temp[0]!=0x64){
		return false;
	}
	return true;
}

const uint16_t ft6336TouchPointAddress[2] = {FT_TP1_REG, FT_TP2_REG}; // 触摸坐标寄存器地址
static uint16_t touchPointX[CTP_MAX_TOUCH]; // 所有触摸点X轴坐标
static uint16_t touchPointY[CTP_MAX_TOUCH]; // 所有触摸点Y轴坐标
static uint8_t oscModeVirtualButtonState[OSC_MODE_VIRTUAL_BUTTON_NUM]; // 示波器模式下虚拟按键状态
static uint8_t generalModeVirtualButtonState[GENERAL_MODE_VIRTUAL_BUTTON_NUM]; // 两种模式均存在的虚拟按键状态
static uint8_t signalGeneratorModeVirtualButtonState[SG_MODE_VIRTUAL_BUTTON_NUM]; // 信号发生器模式下虚拟按键状态

// 示波器模式下虚拟按键尺寸固定定义
static uint16_t oscModeVirtualButton[OSC_MODE_VIRTUAL_BUTTON_NUM][4] = {
	// 示波器模式 右边栏按钮
	{399, 0, 80, 56}, 	// 时基调节按钮
	{399, 66, 80, 56}, 	// 垂直电压偏移调节按钮
	{399, 132, 80, 56}, // 垂直电压档位按钮
	{399, 198, 80, 56}, // 触发边沿设置按钮
	{399, 264, 80, 56}, // 触发电平设置按钮
};

// 各种模式下通用虚拟按键尺寸固定定义
static uint16_t generalModeVirtualButton[GENERAL_MODE_VIRTUAL_BUTTON_NUM][4] = {
	{40, 0, 96, 28}, 		// MODE 示波器/信号发生器模式切换按钮
	{40+100+26, 0, 96, 28}, // RUN/STOP 开始/停止采集按钮
};

// 信号发生器模式下虚拟按键尺寸固定定义
static uint16_t signalGeneratorModeVirtualButton[SG_MODE_VIRTUAL_BUTTON_NUM][4] = {
	{399, 66, 80, 56}, 	// FREQ_BUTTON 输出信号频率按钮
	{399, 132, 80, 56}, // VPP_BUTTON 输出信号峰峰值按钮
	{399, 198, 80, 56}, // DC_BUTTON 输出信号直流偏置按钮
};

// 根据最新有效触摸坐标更新虚拟按键状态
void updateVirtualButtonState(void)
{
	// 更新所有模式下均存在的触摸按键
	for(uint8_t index=0; index<GENERAL_MODE_VIRTUAL_BUTTON_NUM; index++){
		// 判断X轴是否在按钮范围内
		if((touchPointX[0]>=generalModeVirtualButton[index][VIRTUAL_BUTTON_X_START])
			&& (touchPointX[0]<(generalModeVirtualButton[index][VIRTUAL_BUTTON_X_START]+
				generalModeVirtualButton[index][VIRTUAL_BUTTON_X_SIZE]))){
			// 判断Y轴是否在按钮范围内
			if((touchPointY[0]>=generalModeVirtualButton[index][VIRTUAL_BUTTON_Y_START])
				&& (touchPointY[0]<(generalModeVirtualButton[index][VIRTUAL_BUTTON_Y_START]+
					generalModeVirtualButton[index][VIRTUAL_BUTTON_Y_SIZE]))){
				// 确认触摸点位于按键范围内
				if(generalModeVirtualButtonState[index]==VIRTUAL_BUTTON_STATE_OFF){
					generalModeVirtualButtonState[index] = VIRTUAL_BUTTON_STATE_ON;
				}else if(generalModeVirtualButtonState[index]==VIRTUAL_BUTTON_STATE_ON){
					generalModeVirtualButtonState[index] = VIRTUAL_BUTTON_STATE_OFF;
				}
			}
		}
	}

	if(workMode == WORK_MODE_OSC){ // 示波器模式
		for(uint8_t index=0; index<OSC_MODE_VIRTUAL_BUTTON_NUM; index++){
			// 判断X轴是否在按钮范围内
			if((touchPointX[0]>=oscModeVirtualButton[index][VIRTUAL_BUTTON_X_START])
				&& (touchPointX[0]<(oscModeVirtualButton[index][VIRTUAL_BUTTON_X_START]+
					oscModeVirtualButton[index][VIRTUAL_BUTTON_X_SIZE]))){
				// 判断Y轴是否在按钮范围内
				if((touchPointY[0]>=oscModeVirtualButton[index][VIRTUAL_BUTTON_Y_START])
					&& (touchPointY[0]<(oscModeVirtualButton[index][VIRTUAL_BUTTON_Y_START]+
						oscModeVirtualButton[index][VIRTUAL_BUTTON_Y_SIZE]))){
					// 确认触摸点位于按键范围内
					if(oscModeVirtualButtonState[index]==VIRTUAL_BUTTON_STATE_OFF){
						oscModeVirtualButtonState[index] = VIRTUAL_BUTTON_STATE_ON;
					}else if(oscModeVirtualButtonState[index]==VIRTUAL_BUTTON_STATE_ON){
						oscModeVirtualButtonState[index] = VIRTUAL_BUTTON_STATE_OFF;
					}
				}
			}
		}
	}

	if(workMode == WORK_MODE_SG){ // 信号发生器模式
		for(uint8_t index=0; index<SG_MODE_VIRTUAL_BUTTON_NUM; index++){
			// 判断X轴是否在按钮范围内
			if((touchPointX[0]>=signalGeneratorModeVirtualButton[index][VIRTUAL_BUTTON_X_START])
				&& (touchPointX[0]<(signalGeneratorModeVirtualButton[index][VIRTUAL_BUTTON_X_START]+
					signalGeneratorModeVirtualButton[index][VIRTUAL_BUTTON_X_SIZE]))){
				// 判断Y轴是否在按钮范围内
				if((touchPointY[0]>=signalGeneratorModeVirtualButton[index][VIRTUAL_BUTTON_Y_START])
					&& (touchPointY[0]<(signalGeneratorModeVirtualButton[index][VIRTUAL_BUTTON_Y_START]+
						signalGeneratorModeVirtualButton[index][VIRTUAL_BUTTON_Y_SIZE]))){
					// 确认触摸点位于按键范围内
					if(signalGeneratorModeVirtualButtonState[index]==VIRTUAL_BUTTON_STATE_OFF){
						signalGeneratorModeVirtualButtonState[index] = VIRTUAL_BUTTON_STATE_ON;
					}else if(signalGeneratorModeVirtualButtonState[index]==VIRTUAL_BUTTON_STATE_ON){
						signalGeneratorModeVirtualButtonState[index] = VIRTUAL_BUTTON_STATE_OFF;
					}
				}
			}
		}
	}
}

// 更新所有触摸点坐标 返回值为总共检测到的触摸点数量
uint8_t ft6336Scan(void)
{
	uint8_t buf[4];
	uint8_t mode;
	uint16_t tmpX, tmpY;
	i2cReadBuf(FT_TD_STATUS, &mode, 1); // 读取触摸点的状态 获取有多少个触摸点
	if(mode&&(mode<3)){ // 数量有效
		for(uint8_t index=0; index<mode; index++){ // 遍历每个触摸点
			i2cReadBuf(ft6336TouchPointAddress[index], buf, 4); // 读取XY坐标值
			tmpX = ((uint16_t)(buf[0]&0X0F)<<8) + buf[1]; // 原始X轴坐标
			tmpY = ((uint16_t)(buf[2]&0X0F)<<8) + buf[3]; // 原始Y轴坐标
			if(tmpX>319)tmpX=319; // 防止溢出
			if(tmpY>479)tmpY=479; // 防止溢出
			// 将坐标转换为屏幕坐标(触摸芯片输出坐标与屏幕显示坐标不一致)
			touchPointX[index] = 479 - tmpY;
			touchPointY[index] = tmpX;
		}
	}
	return mode;
}

static uint8_t lastTouchValid=0; // 上次触摸是否有效 防止重复扫描同一次操作
// 触摸更新
void touchUpdate(void)
{
	if(!FT_GET_INT()){ // 有触摸(INT引脚为低电平表示存在至少一个触摸点)
		if(lastTouchValid == 0){ // 单次触摸第一次扫描
			uint8_t touchPointNum = ft6336Scan(); // 扫描触摸点
			if(touchPointNum == 1){ // 只有一个触摸点 认为是有效操作
				updateVirtualButtonState(); // 更新虚拟按键状态
			}
		}
		lastTouchValid = 1;
	}else{ // 无任何触摸
		lastTouchValid = 0;
	}
}

// 获取示波器模式下触摸按键状态
uint8_t getOscModeVirtualButtonState(uint8_t index)
{
	if(index<OSC_MODE_VIRTUAL_BUTTON_NUM){
		return oscModeVirtualButtonState[index];
	}else{
		return 2; // error
	}
}

// 直接设置示波器模式下触摸按键状态
void setOscModeVirtualButtonState(uint8_t index, uint8_t state)
{
	if(index<OSC_MODE_VIRTUAL_BUTTON_NUM){
		oscModeVirtualButtonState[index] = state;
	}
}

// 获取两种模式下均存在的触摸按键状态
uint8_t getGeneralModeVirtualButtonState(uint8_t index)
{
	if(index<GENERAL_MODE_VIRTUAL_BUTTON_NUM){
		return generalModeVirtualButtonState[index];
	}else{
		return 2; // error
	}
}

// 直接设置两种模式下均存在的触摸按键状态
void setGeneralModeVirtualButtonState(uint8_t index, uint8_t state)
{
	if(index<GENERAL_MODE_VIRTUAL_BUTTON_NUM){
		generalModeVirtualButtonState[index] = state;
	}
}

// 获取信号发生器模式下触摸按键状态
uint8_t getSignalGeneratorModeVirtualButtonState(uint8_t index)
{
	if(index<SG_MODE_VIRTUAL_BUTTON_NUM){
		return signalGeneratorModeVirtualButtonState[index];
	}else{
		return 2; // error
	}
}

// 直接设置信号发生器模式下触摸按键状态
void setSignalGeneratorModeVirtualButtonState(uint8_t index, uint8_t state)
{
	if(index<SG_MODE_VIRTUAL_BUTTON_NUM){
		signalGeneratorModeVirtualButtonState[index] = state;
	}
}
