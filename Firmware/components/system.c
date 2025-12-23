// 20251222 Wakkk
#include "system.h"
#include "lcd.h"
#include "analog.h"
#include "serial.h"
#include "lcd_touch.h"
#include "bmp.h"
#include <math.h>

//////////////////////////////////////////////////////////////////////////////////////////////////////////
// 按键处理相关变量
static bool button1Down = false;
static bool button2Down = false;
static bool button3Down = false;
static bool lastButton1Down = false;
static bool lastButton2Down = false;
static bool lastButton3Down = false;
// 当前波形采集模式相关变量
static uint16_t waveU16Buffer[LCD_BUFFER_WIDTH]; 	// 显示区域整数坐标缓存
static uint8_t 	voltageDisplayGainIndex = 6; 		// 电压显示比例档位索引
static float 	voltageDisplayOffset = 0.0f; 		// 电压显示偏移量(Volt)
static float 	triggerLevelVolt = 0.0f; 			// 触发电压(Volt) 使用旋钮输入
static uint8_t 	triggerMode = 0; 					// 触发模式 0:上升沿触发 1:下降沿触发
static uint8_t timeBaseIndex = 0; 					// 时间基数档位索引
static float voltageDisplayGain[VOLTAGE_DISPLAY_GAIN_NUM] = {
	0.01f, 0.02f, 0.05f, 0.1f, 0.2f, 0.5f, 1.0f, 2.0f, 5.0f // 一个格子表示多少V
};
// 时基周期分频值查找表
static uint16_t timeBaseTable[TIME_BASE_NUM][2] = {
	// {周期值, 分频值}
	{120-1, 0}, // 20us 因为TIM定时器触发时钟和ADC时钟无法完全对齐，所以无法完全达到2MSPS最高采样(对应分频值112)
	{280-1, 0}, // 50us
	{560-1, 0}, // 100us
	{1120-1, 0}, // 200us
	{2800-1, 0}, // 500us
	{5600-1, 0}, // 1ms
	{11200-1, 0}, // 2ms
	{28000-1, 0}, // 5ms
	{56000-1, 0}, // 10ms 此档位开始需要额外转换时间
	// {56000-1, 2-1}, // 20ms
	// {56000-1, 5-1}, // 50ms
	// {56000-1, 10-1} // 100ms
};
static uint8_t lastOscModeButtonState[OSC_MODE_VIRTUAL_BUTTON_NUM] = {2, 2, 2, 2, 2}; // 记录上一次按键状态
static uint8_t lastSignalGeneratorModeButtonState[SG_MODE_VIRTUAL_BUTTON_NUM] = {2, 2, 2}; // 记录上一次按键状态
extern __IO uint16_t adcBuffer[ADC_SINGLE_SHOT_LEN];
extern uint16_t dacAllSignalBuffer[SIGNAL_TYPE_NUM][DAC_OUTPUT_SIGNAL_BUFFER_LEN];
uint8_t workMode = WORK_MODE_OSC; 	// 当前工作模式(示波器or信号发生器)
uint8_t runState = WORK_MODE_RUN; 	// 当前采集状态(运行or停止)
static uint8_t 	lastWorkMode = 2;  	// 上一次工作模式 用于控制刷新GUI
static uint8_t 	lastRunState = 2;  	// 上一次工作状态 用于控制刷新GUI
static uint8_t 	lastTimeBaseIndex = TIME_BASE_NUM; 	// 上一次时间基数档位索引 用于控制刷新GUI
static uint8_t 	lastTriggerMode = 2; 				// 触发模式 初始无效值确保刷新一次
static uint8_t 	lastVoltageDisplayGainIndex = 9; 	// 显示电压档位 初始无效值确保刷新一次
static float 	lastVoltageDisplayOffset = 100.0f; 	// 显示电压偏置 初始无效值确保刷新一次
static float 	lastTriggerLevelVolt = 100.0f; 		// 触发电平 初始无效值确保刷新一次

static float signalOutputFreq = (float)SG_DEFAULT_FREQ; 	// 信号输出频率
static float signalOutputVpp = 3.3f; 						// 信号输出Vpp
static float signalOutputDc = 3.3f/2.0f; 					// 信号输出DC
static float lastSignalOutputFreq = -1.0f; 					// 上一次信号输出频率
static float lastSignalOutputVpp = -1.0f; 					// 上一次信号输出Vpp
static float lastSignalOutputDc = -1.0f; 					// 上一次信号输出DC
static uint8_t signalGenerateMode = 0; 						// 信号发生器模式(不输出以及各种波形)
static uint8_t lastSignalGenerateMode = SIGNAL_TYPE_NUM; 	// 上一次信号发生器模式
//////////////////////////////////////////////////////////////////////////////////////////////////////////

void systemInit(void)
{
	slog("System Init\r\n");
    wk_delay_ms(100);
	slog("LCD Init\r\n");
    lcdInit();
    lcdClear(BLACK); // 初始化清屏
	slog("Touch Init\r\n");
	if(!ft6336Init()){ // 触摸初始化
		slog("Touch Init Failed\r\n");
	}else{
		slog("Touch Init Success\r\n");
	}

	updateScopeWorkState();
	updateGeneralTopGUI();
	updateScopeRightStaticGUI();
	updateAllSignalBuffer(4095, 2047); // 信号发生器所有波形初始化
	updateSignalOutputDmaBuffer(dacAllSignalBuffer[SIGNAL_NONE], 128); // 默认不输出波形
	signalOutputUpdate(); // 更新DAC输出
}

void systemLoop(void)
{
	updateScopeWorkState(); 		// 更新工作模式和运行状态 fast
	updateGeneralTopGUI();  		// 更新顶部按钮
	if(workMode == WORK_MODE_OSC){ 	// 示波器模式
		updateScopeModeGUI();
	}else if(workMode == WORK_MODE_SG){ // 信号发生器模式
		updateSignalGeneratorModeGUI();
	}
	wk_delay_ms(10); 		// 最小处理间隔
	userInputUpdate(); 		// 用户输入更新(触摸与按键)
	knobAdcUpdatePoll(); 	// 旋钮处理更新
	if(runState == WORK_MODE_RUN){
		signalCaptureStart(); 	// ADC采样更新
	}
}

// 示波器界面整体界面更新
void updateScopeModeGUI(void)
{
	lcdUpdateWave(); 				// 波形显示区域更新 此函数较为耗时
	updateScopeRightStaticGUI(); 	// 更新右侧按钮
	updateScopeRightString(); 		// 更新右侧数值显示
	updateScopeWaveBuffer(); 		// 波形显示触发以及更新 fast
	if(getOscModeVirtualButtonState(VIRTUAL_BUTTON_TRIG_L)){ // 触发电平设置
		triggerLevelVolt = voltageDisplayGain[voltageDisplayGainIndex] * 4.0f * (2.0f * getKnobNorm() - 1.0f);
	}
	if(getOscModeVirtualButtonState(VIRTUAL_BUTTON_V_OFST)){ // 电压偏置设置
		voltageDisplayOffset = voltageDisplayGain[voltageDisplayGainIndex] * 4.0f * (2.0f * getKnobNorm() - 1.0f);
	}
}

// 信号发生器整体界面更新
void updateSignalGeneratorModeGUI(void)
{
	updateSignalGeneratorParameter(); // 更新用户输入波形参数
	updateSignalGeneratorRightStaticGUI(); // 更新右侧按钮
	updateSignalGeneratorRightString(); // 更新右侧数值显示
	lcdUpdateSignalOutput(); // 信号发生器波形预览区域更新	
}

// 将右侧按钮显示区域显示复位 用于模式切换过程
void clearRightStaticGUI(void)
{
	lcdDrawSquare(399, 0, 80, 320, BLACK); // 清除所有按钮
	lcdDrawSquare(0, 0, LCD_BUFFER_X_OFFSET, LCD_HEIGHT, BLACK); // 清除左侧触发电平图标
}

// 强制刷新右侧按钮GUI显示 用于模式切换
void rightButtonForceUpdate(void)
{
	if(workMode == WORK_MODE_OSC){
		for(uint8_t i=0; i<OSC_MODE_VIRTUAL_BUTTON_NUM; i++){
			lastOscModeButtonState[i] = 2; // 强制刷新所有按钮状态
		}
	}
	if(workMode == WORK_MODE_SG){
		for(uint8_t i=0; i<SG_MODE_VIRTUAL_BUTTON_NUM; i++){
			lastSignalGeneratorModeButtonState[i] = 2; // 强制刷新所有按钮状态
		}
	}
}

// 使用ADC旋钮更新波形输出参数
void updateSignalGeneratorParameter(void)
{
	if(getSignalGeneratorModeVirtualButtonState(VIRTUAL_BUTTON_FREQ)){
		uint32_t signalFreqRange = SG_MAX_FREQ - SG_MIN_FREQ; // 信号频率范围(Hz)
		float signalFreq = (float)signalFreqRange * getKnobNorm() + (float)SG_MIN_FREQ; // 信号频率(Hz)
		signalOutputFreq = signalFreq; // 更新信号频率
	}
	if(getSignalGeneratorModeVirtualButtonState(VIRTUAL_BUTTON_VPP)){
		signalOutputVpp = 3.3f * getKnobNorm(); // 峰峰值最大3.3V
	}
	if(getSignalGeneratorModeVirtualButtonState(VIRTUAL_BUTTON_DC)){
		signalOutputDc = 3.3f * getKnobNorm(); // 直流电压偏置最大3.3V
	}
}

// 绘制单个DAC输出预览信号
// xOffset, yOffset: 预览信号绘制坐标偏移量(相对于整体波形预览区域)
// signalBuffer: DAC输出波形数据 数值范围0-4095
void lcdDrawSignal(uint16_t xOffset, uint16_t yOffset, uint16_t* signalBuffer, uint16_t signalLen, bool choosed)
{
	// 绘制波形边框
	if(choosed){ // 选中 加粗绘制
		for(uint16_t i=0; i<160; i++){
			lcdBufferDrawPoint(xOffset+i, yOffset);
			lcdBufferDrawPoint(xOffset+i, yOffset+1);
			lcdBufferDrawPoint(xOffset+i, yOffset+2);
			lcdBufferDrawPoint(xOffset+i, yOffset+78);
			lcdBufferDrawPoint(xOffset+i, yOffset+79);
			lcdBufferDrawPoint(xOffset+i, yOffset+80);
		}
		for(uint16_t i=0; i<80; i++){
			lcdBufferDrawPoint(xOffset, yOffset+i);
			lcdBufferDrawPoint(xOffset+1, yOffset+i);
			lcdBufferDrawPoint(xOffset+2, yOffset+i);
			lcdBufferDrawPoint(xOffset+158, yOffset+i);
			lcdBufferDrawPoint(xOffset+159, yOffset+i);
			lcdBufferDrawPoint(xOffset+160, yOffset+i);
		}
	}else{
		for(uint16_t i=0; i<160; i++){
			lcdBufferDrawPoint(xOffset+i, yOffset);
			lcdBufferDrawPoint(xOffset+i, yOffset+80);
		}
		for(uint16_t i=0; i<80; i++){
			lcdBufferDrawPoint(xOffset, yOffset+i);
			lcdBufferDrawPoint(xOffset+160, yOffset+i);
		}
	}

	xOffset = xOffset+16; // 居中绘制
	if(signalLen != 128)return;
	uint16_t yStart = (uint16_t)((float)signalBuffer[0]/4095.0f * 80.0f);
	uint16_t yEnd = (uint16_t)((float)signalBuffer[127]/4095.0f * 80.0f);
	for(uint16_t x=0; x<127; x++){ // 仅仅适用于波形长度为128的情况 简化表示
		uint16_t y1 = (uint16_t)((float)signalBuffer[x]/4095.0f * 80.0f);
		uint16_t y2 = (uint16_t)((float)signalBuffer[x+1]/4095.0f * 80.0f);
		if(x==0)y1=yEnd;
		if(x==126)y2=yStart;
		lcdBufferDrawLine(xOffset+x, yOffset+80-y1, xOffset+x+1, yOffset+80-y2);
	}
}

// 信号发生器波形预览区域更新
void lcdUpdateSignalOutput(void)
{
	lcdBufferMemoryClear(); // 复位绘制区域内存
	lcdDrawSignal(0, 0, dacAllSignalBuffer[SIGNAL_NONE], getSignalOutputLen(), signalGenerateMode == SIGNAL_NONE); // SIGNAL_NONE
	lcdDrawSignal(168, 0, dacAllSignalBuffer[SIGNAL_SINE], getSignalOutputLen(), signalGenerateMode == SIGNAL_SINE); // SIGNAL_SINE
	lcdDrawSignal(0, 87, dacAllSignalBuffer[SIGNAL_SQUARE], getSignalOutputLen(), signalGenerateMode == SIGNAL_SQUARE); // SIGNAL_SQUARE
	lcdDrawSignal(168, 87, dacAllSignalBuffer[SIGNAL_TRIANGLE], getSignalOutputLen(), signalGenerateMode == SIGNAL_TRIANGLE); // SIGNAL_TRIANGLE
	lcdDrawSignal(0, 175, dacAllSignalBuffer[SIGNAL_SAWTOOTH], getSignalOutputLen(), signalGenerateMode == SIGNAL_SAWTOOTH); // SIGNAL_SAWTOOTH
	lcdDrawSignal(168, 175, dacAllSignalBuffer[SIGNAL_INVERSE_SAWTOOTH], getSignalOutputLen(), signalGenerateMode == SIGNAL_INVERSE_SAWTOOTH); // SIGNAL_INVERSE_SAWTOOTH
	lcdUpdateBitBuffer(WHITE); // 显示波形更新
}

// 更新信号发生器右侧显示GUI
void updateSignalGeneratorRightStaticGUI(void)
{
	uint16_t x, y;
	uint16_t tmpColor;

	// 信号输出频率GUI更新
	if(getSignalGeneratorModeVirtualButtonState(VIRTUAL_BUTTON_FREQ) != lastSignalGeneratorModeButtonState[VIRTUAL_BUTTON_FREQ]){
		lastSignalGeneratorModeButtonState[VIRTUAL_BUTTON_FREQ] = getSignalGeneratorModeVirtualButtonState(VIRTUAL_BUTTON_FREQ);
		lastSignalOutputFreq = -1.0f; // 强制刷新频率显示
		if(lastSignalGeneratorModeButtonState[VIRTUAL_BUTTON_FREQ] == 0){ // OFF
			tmpColor = V_OFST_COLOR;
		}else{ // ON
			tmpColor = V_OFST_COLOR_ON;
		}
		lcdDrawBmp(bmp1, 399, 66, 80, 56, tmpColor, BLACK);
		calcCenter(399, 66, 80, 28, 12*4, 24, &x, &y);
		lcdDrawString(x, y, "FREQ", BLACK, tmpColor, 24, 0); // 信号输出频率
	}

	// 信号输出峰峰值GUI更新
	if(getSignalGeneratorModeVirtualButtonState(VIRTUAL_BUTTON_VPP) != lastSignalGeneratorModeButtonState[VIRTUAL_BUTTON_VPP]){
		lastSignalGeneratorModeButtonState[VIRTUAL_BUTTON_VPP] = getSignalGeneratorModeVirtualButtonState(VIRTUAL_BUTTON_VPP);
		lastSignalOutputVpp = -1.0f; // 强制刷新峰峰值显示
		if(lastSignalGeneratorModeButtonState[VIRTUAL_BUTTON_VPP] == 0){ // OFF
			tmpColor = V_UNIT_COLOR;
		}else{ // ON
			tmpColor = V_UNIT_COLOR_ON;
		}
		lcdDrawBmp(bmp1, 399, 132, 80, 56, tmpColor, BLACK);
		calcCenter(399, 132, 80, 28, 12*3, 24, &x, &y);
		lcdDrawString(x, y, "VPP", BLACK, tmpColor, 24, 0); // 信号输出峰峰值
	}

	// 信号输出直流分量GUI更新
	if(getSignalGeneratorModeVirtualButtonState(VIRTUAL_BUTTON_DC) != lastSignalGeneratorModeButtonState[VIRTUAL_BUTTON_DC]){
		lastSignalGeneratorModeButtonState[VIRTUAL_BUTTON_DC] = getSignalGeneratorModeVirtualButtonState(VIRTUAL_BUTTON_DC);
		lastSignalOutputDc = -1.0f; // 强制刷新直流分量显示
		if(lastSignalGeneratorModeButtonState[VIRTUAL_BUTTON_DC] == 0){ // OFF
			tmpColor = TRIG_M_COLOR;
		}else{ // ON
			tmpColor = TRIG_M_COLOR_ON;
		}
		lcdDrawBmp(bmp1, 399, 198, 80, 56, tmpColor, BLACK);
		calcCenter(399, 198, 80, 28, 12*2, 24, &x, &y);
		lcdDrawString(x, y, "DC", BLACK, tmpColor, 24, 0); // 信号输出直流分量
	}
}

// 更新信号发生器右边栏文字动态显示部分
void updateSignalGeneratorRightString(void)
{
	uint16_t x, y;
	static uint8_t charBuffer[12]; // 函数字符显示缓存

	// 更新当前显示波形类型(虽然显示不在这里刷新 但是需要更新DMA Buffer)
	if(lastSignalGenerateMode != signalGenerateMode){
		lastSignalGenerateMode = signalGenerateMode;
		updateSignalOutputDmaBuffer(dacAllSignalBuffer[signalGenerateMode], getSignalOutputLen());
	}

	// 输出频率显示
	if(signalOutputFreq != lastSignalOutputFreq){
		lastSignalOutputFreq = signalOutputFreq;
		dacTimerUpdate(signalOutputFreq); // 更新定时器输出
		float showFreq = signalOutputFreq/1000.0f; // 显示频率单位固定为kHz
		if(showFreq < 10.0f){
			calcCenter(399, 66+28, 80, 28, 12*6, 24, &x, &y);
			snprintf(charBuffer, 12, " %.2fK", showFreq);
		}else{
			calcCenter(399, 66+28, 80, 28, 12*6, 24, &x, &y);
			snprintf(charBuffer, 12, "%.2fK", showFreq);
		}
		lcdDrawString(x, y, charBuffer, WHITE, BLACK, 24, 0);
	}

	// 输出峰峰值显示
	if(signalOutputVpp != lastSignalOutputVpp){
		calcCenter(399, 132+28, 80, 28, 12*6, 24, &x, &y);
		snprintf(charBuffer, 12, "%.3fV", signalOutputVpp);
		lcdDrawString(x, y, charBuffer, WHITE, BLACK, 24, 0);
		lastSignalOutputVpp = signalOutputVpp;
		// 更新所有波形Buffer
		updateAllSignalBuffer((uint16_t)(signalOutputVpp/3.3f*4095.0f), (uint16_t)(signalOutputDc/3.3f*4095.0f));
		updateSignalOutputDmaBuffer(dacAllSignalBuffer[signalGenerateMode], getSignalOutputLen());
	}

	// 输出直流分量显示
	if(signalOutputDc != lastSignalOutputDc){
		calcCenter(399, 198+28, 80, 28, 12*6, 24, &x, &y);
		snprintf(charBuffer, 12, "%.3fV", signalOutputDc);
		lcdDrawString(x, y, charBuffer, WHITE, BLACK, 24, 0);
		lastSignalOutputDc = signalOutputDc;
		// 更新所有波形Buffer
		updateAllSignalBuffer((uint16_t)(signalOutputVpp/3.3f*4095.0f), (uint16_t)(signalOutputDc/3.3f*4095.0f));
		updateSignalOutputDmaBuffer(dacAllSignalBuffer[signalGenerateMode], getSignalOutputLen());
	}
}

// 示波器波形显示区域更新
void lcdUpdateWave(void)
{
	lcdBufferMemoryClear(); // 复位波形绘制区域内存
	for(uint16_t i=0; i<(LCD_BUFFER_WIDTH-1); i++){ // 缓冲区波形绘制
		lcdBufferDrawLine(
			i,	waveU16Buffer[i],
			i+1,waveU16Buffer[i+1]
		);
	}
	lcdBufferDrawGrid(40, 32, 4); 	// 绘制网格
	lcdUpdateBitBuffer(WHITE); 		// 显示波形更新
}

// 根据触发电平寻找触发索引 并更新波形显示Buffer
// 返回值表示是否成功触发
bool updateScopeWaveBuffer(void)
{
	int32_t triggerIndex = findTriggerIndex(rawVoltToAdcValue(triggerLevelVolt), 10, triggerMode);
	if(triggerIndex >= 0){ // 寻找到有效触发
		for(uint16_t i=0; i<LCD_BUFFER_WIDTH; i++){
			if(i+triggerIndex < ADC_SINGLE_SHOT_LEN){ // 防止越界
				waveU16Buffer[i] = 
				voltToWaveBuffer(
					voltageDisplayGain[voltageDisplayGainIndex], voltageDisplayOffset, adcValueToRawVolt(adcBuffer[i+triggerIndex]));
			}else{
				waveU16Buffer[i] = 
				voltToWaveBuffer(
					voltageDisplayGain[voltageDisplayGainIndex], voltageDisplayOffset, 0.0f); // 超出范围 直接设置为0V
			}
		}
		return true;
	}else{ // 无有效触发 直接从头绘制
		for(uint16_t i=0; i<LCD_BUFFER_WIDTH; i++){
			waveU16Buffer[i] = 
			voltToWaveBuffer(
				voltageDisplayGain[voltageDisplayGainIndex], voltageDisplayOffset, adcValueToRawVolt(adcBuffer[i]));
		}
		return false;
	}
}

// 更新主要工作状态
void updateScopeWorkState(void)
{
	if(getGeneralModeVirtualButtonState(VIRTUAL_BUTTON_MODE) == 0){ // 示波器模式
		workMode = WORK_MODE_OSC;
	}else if(getGeneralModeVirtualButtonState(VIRTUAL_BUTTON_MODE) == 1){ // 信号发生器模式
		workMode = WORK_MODE_SG;
	}

	if(getGeneralModeVirtualButtonState(VIRTUAL_BUTTON_RUN_STOP) == 0){ // RUN
		runState = WORK_MODE_RUN;
	}else if(getGeneralModeVirtualButtonState(VIRTUAL_BUTTON_RUN_STOP) == 1){ // STOP
		runState = WORK_MODE_STOP;
	}
}

// 更新顶部通用GUI
void updateGeneralTopGUI(void)
{
	uint16_t x, y;
	// 工作模式GUI更新
	if(lastWorkMode != workMode){ // 发生工作模式切换
		lastWorkMode = workMode;
		if(workMode == WORK_MODE_OSC){ // 进入示波器模式
			lcdDrawBmp(bmp2, 40, 0, 96, 28, WORK_MODE_OSC_COLOR, BLACK);
			calcCenter(40, 0, 96, 28, 12*3, 24, &x, &y);
			lcdDrawString(x, y, "OSC", BLACK, WORK_MODE_OSC_COLOR, 24, 0);
			clearRightStaticGUI(); // 清除右侧按钮显示
			rightButtonForceUpdate();
		}else{ // 进入信号发生器模式
			lcdDrawBmp(bmp2, 40, 0, 96, 28, WORK_MODE_SG_COLOR, BLACK);
			calcCenter(40, 0, 96, 28, 12*2, 24, &x, &y);
			lcdDrawString(x, y, "SG", BLACK, WORK_MODE_SG_COLOR, 24, 0);
			clearRightStaticGUI(); // 清除右侧按钮显示
			rightButtonForceUpdate();
		}
	}
	// 运行状态GUI更新
	if(lastRunState != runState){
		lastRunState = runState;
		if(runState == WORK_MODE_RUN){
			lcdDrawBmp(bmp2, 40+100+26, 0, 96, 28, WORK_MODE_RUN_COLOR, BLACK);
			calcCenter(40+100+26, 0, 96, 28, 12*3, 24, &x, &y);
			lcdDrawString(x, y, "RUN", BLACK, WORK_MODE_RUN_COLOR, 24, 0);
		}else{
			lcdDrawBmp(bmp2, 40+100+26, 0, 96, 28, WORK_MODE_STOP_COLOR, BLACK);
			calcCenter(40+100+26, 0, 96, 28, 12*4, 24, &x, &y);
			lcdDrawString(x, y, "STOP", BLACK, WORK_MODE_STOP_COLOR, 24, 0);
		}
	}
}

// 更新示波器右侧显示GUI
void updateScopeRightStaticGUI(void)
{
	uint16_t x, y;
	uint16_t tmpColor;

	if(getOscModeVirtualButtonState(VIRTUAL_BUTTON_TB) != lastOscModeButtonState[VIRTUAL_BUTTON_TB]){
		lastOscModeButtonState[VIRTUAL_BUTTON_TB] = getOscModeVirtualButtonState(VIRTUAL_BUTTON_TB);
		lastTimeBaseIndex = TIME_BASE_NUM; // 时间基数档位设置为无效值确保刷新一次
		if(lastOscModeButtonState[VIRTUAL_BUTTON_TB] == 0){ // OFF
			tmpColor = TB_COLOR;
		}else{ // ON
			tmpColor = TB_COLOR_ON;
		}
		lcdDrawBmp(bmp1, 399, 0, 80, 56, tmpColor, BLACK);
		calcCenter(399, 0, 80, 28, 12*2, 24, &x, &y);
		lcdDrawString(x, y, "TB", BLACK, tmpColor, 24, 0); // 时基
	}

	if(getOscModeVirtualButtonState(VIRTUAL_BUTTON_V_OFST) != lastOscModeButtonState[VIRTUAL_BUTTON_V_OFST]){
		lastOscModeButtonState[VIRTUAL_BUTTON_V_OFST] = getOscModeVirtualButtonState(VIRTUAL_BUTTON_V_OFST);
		lastVoltageDisplayOffset = 100.0f; // 显示电压偏置设置为无效值确保刷新一次
		if(lastOscModeButtonState[VIRTUAL_BUTTON_V_OFST] == 0){ // OFF
			tmpColor = V_OFST_COLOR;
		}else{ // ON
			tmpColor = V_OFST_COLOR_ON;
		}
		lcdDrawBmp(bmp1, 399, 66, 80, 56, tmpColor, BLACK);
		calcCenter(399, 66, 80, 28, 12*6, 24, &x, &y);
		lcdDrawString(x, y, "V-OFST", BLACK, tmpColor, 24, 0); // 电压偏移
	}

	if(getOscModeVirtualButtonState(VIRTUAL_BUTTON_V_UNIT) != lastOscModeButtonState[VIRTUAL_BUTTON_V_UNIT]){
		lastOscModeButtonState[VIRTUAL_BUTTON_V_UNIT] = getOscModeVirtualButtonState(VIRTUAL_BUTTON_V_UNIT);
		lastVoltageDisplayGainIndex = 9; // 显示电压档位设置为无效值确保刷新一次
		if(lastOscModeButtonState[VIRTUAL_BUTTON_V_UNIT] == 0){ // OFF
			tmpColor = V_UNIT_COLOR;
		}else{ // ON
			tmpColor = V_UNIT_COLOR_ON;
		}
		lcdDrawBmp(bmp1, 399, 132, 80, 56, tmpColor, BLACK);
		calcCenter(399, 132, 80, 28, 12*6, 24, &x, &y);
		lcdDrawString(x, y, "V-UNIT", BLACK, tmpColor, 24, 0); // 电压档位
	}

	if(getOscModeVirtualButtonState(VIRTUAL_BUTTON_TRIG_M) != lastOscModeButtonState[VIRTUAL_BUTTON_TRIG_M]){
		lastOscModeButtonState[VIRTUAL_BUTTON_TRIG_M] = getOscModeVirtualButtonState(VIRTUAL_BUTTON_TRIG_M);
		lastTriggerMode = 2; // 触发模式设置为无效值确保刷新一次
		if(lastOscModeButtonState[VIRTUAL_BUTTON_TRIG_M] == 0){ // OFF
			tmpColor = TRIG_M_COLOR;
		}else{ // ON
			tmpColor = TRIG_M_COLOR_ON;
		}
		lcdDrawBmp(bmp1, 399, 198, 80, 56, tmpColor, BLACK);
		calcCenter(399, 198, 80, 28, 12*6, 24, &x, &y);
		lcdDrawString(x, y, "TRIG-M", BLACK, tmpColor, 24, 0); // 触发边沿
	}

	if(getOscModeVirtualButtonState(VIRTUAL_BUTTON_TRIG_L) != lastOscModeButtonState[VIRTUAL_BUTTON_TRIG_L]){
		lastOscModeButtonState[VIRTUAL_BUTTON_TRIG_L] = getOscModeVirtualButtonState(VIRTUAL_BUTTON_TRIG_L);
		lastTriggerLevelVolt = 100.0f; // 触发电平设置为无效值确保刷新一次
		if(lastOscModeButtonState[VIRTUAL_BUTTON_TRIG_L] == 0){ // OFF
			tmpColor = TRIG_L_COLOR;
		}else{ // ON
			tmpColor = TRIG_L_COLOR_ON;
		}
		lcdDrawBmp(bmp1, 399, 264, 80, 56, tmpColor, BLACK);
		calcCenter(399, 264, 80, 28, 12*6, 24, &x, &y);
		lcdDrawString(x, y, "TRIG-L", BLACK, tmpColor, 24, 0); // 触发电平
	}
}

// 更新右边栏文字动态显示部分
void updateScopeRightString(void)
{
	uint16_t x, y;
	static uint8_t charBuffer[8]; // 函数字符显示缓存

	// 水平时基显示
	// 20us 50us 100us 200us 500us 1ms 2ms 5ms 10ms 20ms 50ms 100ms
	if(lastTimeBaseIndex != timeBaseIndex){
		switch(timeBaseIndex){
			case 0: // 20us
				calcCenter(399, 28, 80, 28, 12*5, 24, &x, &y);
				lcdDrawString(x, y, " 20us", WHITE, BLACK, 24, 0);
				break;
			case 1: // 50us
				calcCenter(399, 28, 80, 28, 12*5, 24, &x, &y);
				lcdDrawString(x, y, " 50us", WHITE, BLACK, 24, 0);
				break;
			case 2: // 100us
				calcCenter(399, 28, 80, 28, 12*5, 24, &x, &y);
				lcdDrawString(x, y, "100us", WHITE, BLACK, 24, 0);
				break;
			case 3: // 200us
				calcCenter(399, 28, 80, 28, 12*5, 24, &x, &y);
				lcdDrawString(x, y, "200us", WHITE, BLACK, 24, 0);
				break;
			case 4: // 500us
				calcCenter(399, 28, 80, 28, 12*5, 24, &x, &y);
				lcdDrawString(x, y, "500us", WHITE, BLACK, 24, 0);
				break;
			case 5: // 1ms
				calcCenter(399, 28, 80, 28, 12*5, 24, &x, &y);
				lcdDrawString(x, y, "  1ms", WHITE, BLACK, 24, 0);
				break;
			case 6: // 2ms
				calcCenter(399, 28, 80, 28, 12*5, 24, &x, &y);
				lcdDrawString(x, y, "  2ms", WHITE, BLACK, 24, 0);
				break;
			case 7: // 5ms
				calcCenter(399, 28, 80, 28, 12*5, 24, &x, &y);
				lcdDrawString(x, y, "  5ms", WHITE, BLACK, 24, 0);
				break;
			case 8: // 10ms
				calcCenter(399, 28, 80, 28, 12*5, 24, &x, &y);
				lcdDrawString(x, y, " 10ms", WHITE, BLACK, 24, 0);
				break;
			case 9: // 20ms
				calcCenter(399, 28, 80, 28, 12*5, 24, &x, &y);
				lcdDrawString(x, y, " 20ms", WHITE, BLACK, 24, 0);
				break;
			case 10: // 50ms
				calcCenter(399, 28, 80, 28, 12*5, 24, &x, &y);
				lcdDrawString(x, y, " 50ms", WHITE, BLACK, 24, 0);
				break;
			case 11: // 100ms
				calcCenter(399, 28, 80, 28, 12*5, 24, &x, &y);
				lcdDrawString(x, y, "100ms", WHITE, BLACK, 24, 0);
				break;
			default:
				break; // Error
		}
		lastTimeBaseIndex = timeBaseIndex;
	}

	// 电压偏移显示
	if(voltageDisplayOffset != lastVoltageDisplayOffset){
		if(voltageDisplayOffset < 0.0f){
			snprintf(charBuffer, 8, "%.2fV", voltageDisplayOffset);
		}else{
			snprintf(charBuffer, 8, " %.2fV", voltageDisplayOffset);
		}
		calcCenter(399, 66+28, 80, 28, 12*6, 24, &x, &y);
		lcdDrawString(x, y, charBuffer, WHITE, BLACK, 24, 0);
		lastVoltageDisplayOffset = voltageDisplayOffset;
	}

	// 电压档位显示
	if(voltageDisplayGainIndex != lastVoltageDisplayGainIndex){
		switch(voltageDisplayGainIndex){
			case 0:
				calcCenter(399, 132+28, 80, 28, 12*5, 24, &x, &y);
				lcdDrawString(x, y, " 10mV", WHITE, BLACK, 24, 0);
				break;
			case 1:
				calcCenter(399, 132+28, 80, 28, 12*5, 24, &x, &y);
				lcdDrawString(x, y, " 20mV", WHITE, BLACK, 24, 0);
				break;
			case 2:
				calcCenter(399, 132+28, 80, 28, 12*5, 24, &x, &y);
				lcdDrawString(x, y, " 50mV", WHITE, BLACK, 24, 0);
				break;
			case 3:
				calcCenter(399, 132+28, 80, 28, 12*5, 24, &x, &y);
				lcdDrawString(x, y, "100mV", WHITE, BLACK, 24, 0);
				break;
			case 4:
				calcCenter(399, 132+28, 80, 28, 12*5, 24, &x, &y);
				lcdDrawString(x, y, "200mV", WHITE, BLACK, 24, 0);
				break;
			case 5:
				calcCenter(399, 132+28, 80, 28, 12*5, 24, &x, &y);
				lcdDrawString(x, y, "500mV", WHITE, BLACK, 24, 0);
				break;
			case 6:
				calcCenter(399, 132+28, 80, 28, 12*5, 24, &x, &y);
				lcdDrawString(x, y, "   1V", WHITE, BLACK, 24, 0);
				break;
			case 7:
				calcCenter(399, 132+28, 80, 28, 12*5, 24, &x, &y);
				lcdDrawString(x, y, "   2V", WHITE, BLACK, 24, 0);
				break;
			case 8:
				calcCenter(399, 132+28, 80, 28, 12*5, 24, &x, &y);
				lcdDrawString(x, y, "   5V", WHITE, BLACK, 24, 0);
				break;
			default:
				break; // Error
		}
		lastVoltageDisplayGainIndex = voltageDisplayGainIndex;
	}

	// 触发边沿显示
	if(triggerMode != lastTriggerMode){
		if(triggerMode == 0){ // 上升沿触发
			calcCenter(399, 198+28, 80, 28, 12*4, 24, &x, &y);
			lcdDrawString(x, y, " UP ", WHITE, BLACK, 24, 0);
		}else if(triggerMode == 1){ // 下降沿触发
			calcCenter(399, 198+28, 80, 28, 12*4, 24, &x, &y);
			lcdDrawString(x, y, "DOWN", WHITE, BLACK, 24, 0);
		}else{ // Error
			calcCenter(399, 198+28, 80, 28, 12*4, 24, &x, &y);
			lcdDrawString(x, y, "    ", WHITE, BLACK, 24, 0);
		}
		lastTriggerMode = triggerMode;
	}

	// 触发电平显示
	if(triggerLevelVolt != lastTriggerLevelVolt){ // 触发电平发生改变
		if(triggerLevelVolt < 0.0f){
			snprintf(charBuffer, 8, "%.2fV", triggerLevelVolt);
		}else{
			snprintf(charBuffer, 8, " %.2fV", triggerLevelVolt);
		}
		calcCenter(399, 264+28, 80, 28, 12*6, 24, &x, &y);
		lcdDrawString(x, y, charBuffer, WHITE, BLACK, 24, 0);
		lastTriggerLevelVolt = triggerLevelVolt;
		// 绘制触发位置图标
		uint16_t y = voltToWaveBuffer(voltageDisplayGain[voltageDisplayGainIndex], voltageDisplayOffset, triggerLevelVolt);
		lcdDrawSquare(0, 0, LCD_BUFFER_X_OFFSET, LCD_HEIGHT, BLACK); // 复位触发图标背景
		lcdDrawBmp(bmp3, 15, LCD_BUFFER_Y_OFFSET+y-7, 24, 15, BLUE, BLACK); // 绘制触发箭头图标
	}
}

// 用户输入更新 尽可能高频调用
void userInputUpdate(void)
{
	buttonUpdate(); 	// 按键更新
	touchUpdate(); 		// 触摸按键处理更新
}

// 左边按键按下处理函数
void buttonLeftCallback(void)
{
	if(workMode == WORK_MODE_OSC){
		if(getOscModeVirtualButtonState(VIRTUAL_BUTTON_TB)){ // 时基减少
			if(timeBaseIndex == 0){
				timeBaseIndex = TIME_BASE_NUM-1; // Loop
			}else{
				timeBaseIndex--;
			}
			adcTimerUpdate();
		}

		if(getOscModeVirtualButtonState(VIRTUAL_BUTTON_V_UNIT)){ // 垂直电压档位减少
			if(voltageDisplayGainIndex == 0){
				voltageDisplayGainIndex = VOLTAGE_DISPLAY_GAIN_NUM-1; // Loop
			}else{
				voltageDisplayGainIndex--;
			}
		}

		if(getOscModeVirtualButtonState(VIRTUAL_BUTTON_TRIG_M)){ // 触发模式切换
			if(triggerMode == 0){
				triggerMode = 1; // 切换为下降沿触发
			}else{
				triggerMode = 0; // 切换为上升沿触发
			}
		}
	}

	if(workMode == WORK_MODE_SG){
		if(signalGenerateMode == 0){
			signalGenerateMode = SIGNAL_TYPE_NUM-1; // Loop
		}else{
			signalGenerateMode--;
		}
	}
}

// 右边按键按下处理函数
void buttonRightCallback(void)
{
	if(workMode == WORK_MODE_OSC){
		if(getOscModeVirtualButtonState(VIRTUAL_BUTTON_TB)){ // 时基增加
			if(timeBaseIndex == TIME_BASE_NUM-1){
				timeBaseIndex = 0; // Loop
			}else{
				timeBaseIndex++;
			}
			adcTimerUpdate();
		}

		if(getOscModeVirtualButtonState(VIRTUAL_BUTTON_V_UNIT)){ // 垂直电压档位增加
			if(voltageDisplayGainIndex == VOLTAGE_DISPLAY_GAIN_NUM-1){
				voltageDisplayGainIndex = 0; // Loop
			}else{
				voltageDisplayGainIndex++;
			}
		}

		if(getOscModeVirtualButtonState(VIRTUAL_BUTTON_TRIG_M)){ // 触发模式切换
			if(triggerMode == 0){
				triggerMode = 1; // 切换为下降沿触发
			}else{
				triggerMode = 0; // 切换为上升沿触发
			}
		}
	}

	if(workMode == WORK_MODE_SG){
		if(signalGenerateMode == SIGNAL_TYPE_NUM-1){
			signalGenerateMode = 0; // Loop
		}else{
			signalGenerateMode++;
		}
	}
}

// 中间按键按下处理函数
void buttonMiddleCallback(void)
{
	if(workMode == WORK_MODE_OSC){
		// 运行/停止
		if(runState == WORK_MODE_RUN){
			runState = WORK_MODE_STOP;
			setGeneralModeVirtualButtonState(VIRTUAL_BUTTON_RUN_STOP, 1);
		}else if(runState == WORK_MODE_STOP){
			runState = WORK_MODE_RUN;
			setGeneralModeVirtualButtonState(VIRTUAL_BUTTON_RUN_STOP, 0);
		}
	}

	// 信号发生器参数复位
	if(workMode == WORK_MODE_SG){
		signalOutputFreq = (float)SG_DEFAULT_FREQ; // 信号输出频率
		signalOutputVpp = 3.3f; 	// 信号输出Vpp
		signalOutputDc = 3.3f/2.0f; // 信号输出DC
	}
}

// 按键处理函数
void buttonUpdate(void)
{
	button1Down = !BUTTON1();
	button2Down = !BUTTON2();
	button3Down = !BUTTON3();
	if(button1Down && !lastButton1Down){ // 按键1下降沿
		buttonLeftCallback();
	}
	if(button2Down && !lastButton2Down){ // 按键2下降沿
		buttonMiddleCallback();
	}
	if(button3Down && !lastButton3Down){ // 按键3下降沿
		buttonRightCallback();
	}
	lastButton1Down = button1Down;
	lastButton2Down = button2Down;
	lastButton3Down = button3Down;
}

// 将实际电压转换为LCD显示坐标
// scale: 单格表示多少V电压(上下方向共8格)
// offset: 电压偏移量
// volt: 要绘制的电压值
uint16_t voltToWaveBuffer(float scale, float offset, float volt)
{
	float value = (float)LCD_BUFFER_HEIGHT / 2.0f + (volt - offset) / scale * (float)(LCD_BUFFER_HEIGHT/8);
	if(value < 0.0f)value = 0.0f;
	if(value > (float)(LCD_BUFFER_HEIGHT-1))value = (float)(LCD_BUFFER_HEIGHT-1);
	return (uint16_t)(LCD_BUFFER_HEIGHT - 1 - (uint16_t)value);
}

// 将ADC数值转换为Y轴绘制坐标
// 垂直坐标范围0-255 对应ADC数值范围0-4095
uint16_t adcValueToDraw(uint16_t adcValue)
{
	float volt = (float)adcValue*3.3f/4095.0f;
	float y = volt*255.0f/3.3f;
	return (uint16_t)y;
}

// 根据分频值更新触发ADC的定时器参数
void adcTimerUpdate(void)
{
	tmr_base_init(TMR3, timeBaseTable[timeBaseIndex][0], timeBaseTable[timeBaseIndex][1]);
}

// 根据目标频率更新DAC的定时器参数
#define DIV_SEARCH_RANGE 200 // 分频值搜索范围
void dacTimerUpdate(int32_t goalFreq)
{
	if(goalFreq < SG_MIN_FREQ)goalFreq = SG_MIN_FREQ;
	if(goalFreq > SG_MAX_FREQ)goalFreq = SG_MAX_FREQ;
	goalFreq = goalFreq * 128.0f;
	// 简单的分频值计算方法 但是误差较大
	// uint32_t div = (uint32_t)sqrtf(224000000.0f / (float)goalFreq);
	// if(div > 65535)div = 65535;
	// tmr_base_init(TMR4, div-1, div-1);

	// 20251222 改进分频值计算方法 可能比较暴力 但是精度提高很多
	int32_t totalDiv = 224000000 / goalFreq;	
	int32_t simpleDiv = (int32_t)sqrtf(totalDiv); // 参考分频值

	int32_t divA, divB; // 分频值 周期值
	int32_t error = (int32_t)100000000000; // 频率误差值
	int32_t indexA = DIV_SEARCH_RANGE/2, indexB = DIV_SEARCH_RANGE/2; // 误差最小数值索引
	for(int32_t i = 0; i < DIV_SEARCH_RANGE; i++){
		for(int32_t j = 0; j < DIV_SEARCH_RANGE; j++){
			divA = simpleDiv - DIV_SEARCH_RANGE/2 + i;
			divB = simpleDiv - DIV_SEARCH_RANGE/2 + j;
			if(divA < 1)divA = 1;
			if(divB < 2)divB = 2;
			int32_t freq = 224000000 / (divA*divB);
			if(abs(freq - goalFreq) <= error){
				error = abs(freq - goalFreq);
				indexA = i;
				indexB = j;
			}
		}
	}
	divA = simpleDiv - DIV_SEARCH_RANGE/2 + indexA;
	divB = simpleDiv - DIV_SEARCH_RANGE/2 + indexB;
	if(divA < 1)divA = 1;
	if(divB < 2)divB = 2;
	tmr_base_init(TMR4, divA-1, divB-1);
}
