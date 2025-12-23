#pragma once
// 20251222 Wakkk
#include <stdint.h>
#include <stdbool.h>

#include "wk_spi.h"
#include "wk_usart.h"
#include "wk_gpio.h"
#include "wk_system.h"
#include "wk_dma.h"
#include "wk_tmr.h"
#include "at32f403a_407_wk_config.h"

void systemInit(void);
void systemLoop(void);

#define SPI2TX_DMA_CHANNEL  DMA1_CHANNEL1
#define ADC1_DMA_CHANNEL    DMA1_CHANNEL2
#define DAC_DMA_CHANNEL     DMA1_CHANNEL3

#define BUTTON1() gpio_input_data_bit_read(BUTTON1_GPIO_PORT, BUTTON1_PIN)
#define BUTTON2() gpio_input_data_bit_read(BUTTON2_GPIO_PORT, BUTTON2_PIN)
#define BUTTON3() gpio_input_data_bit_read(BUTTON3_GPIO_PORT, BUTTON3_PIN)
void buttonUpdate(void);
void userInputUpdate(void);
void buttonLeftCallback(void);
void buttonRightCallback(void);
void buttonMiddleCallback(void);

void adcTimerUpdate(void);
void updateScopeRightStaticGUI(void);
uint16_t voltToWaveBuffer(float scale, float offset, float volt);
uint16_t adcValueToDraw(uint16_t adcValue);
void updateScopeRightString(void);
void updateGeneralTopGUI(void);
void updateScopeWorkState(void);
bool updateScopeWaveBuffer(void);
void lcdUpdateWave(void);
void updateScopeModeGUI(void);
void updateSignalGeneratorModeGUI(void);
void updateSignalGeneratorRightString(void);
void updateSignalGeneratorParameter(void);
void updateSignalGeneratorRightStaticGUI(void);
void clearRightStaticGUI(void);
void rightButtonForceUpdate(void);
void lcdDrawSignal(uint16_t xOffset, uint16_t yOffset, uint16_t* signalBuffer, uint16_t signalLen, bool choosed);
void lcdUpdateSignalOutput(void);
void dacTimerUpdate(int32_t goalFreq);

// 电压显示比例档位数量 [0.01f, 0.02f, 0.05f, 0.1f, 0.2f, 0.5f, 1.0f, 2.0f, 5.0f] 一个格子表示多少V
#define VOLTAGE_DISPLAY_GAIN_NUM 9
// 时间基数档位数量 最大12 [20us 50us 100us 200us 500us 1ms 2ms 5ms 10ms 20ms 50ms 100ms]
#define TIME_BASE_NUM 9
// 示波器工作模式定义
#define WORK_MODE_OSC 0 // 示波器模式
#define WORK_MODE_SG  1 // 信号发生器模式
// 示波器运行状态定义
#define WORK_MODE_RUN 0  // 正在采集
#define WORK_MODE_STOP 1 // 停止采集
// 示波器不同按钮以及状态颜色定义
#define WORK_MODE_OSC_COLOR 	YELLOW      // 示波器模式按钮颜色
#define WORK_MODE_SG_COLOR  	GBLUE       // 信号发生器模式按钮颜色
#define WORK_MODE_RUN_COLOR 	GREEN       // 示波器运行按钮颜色
#define WORK_MODE_STOP_COLOR 	RED         // 示波器停止按钮颜色
#define TB_COLOR	 			GREEN       // 时基按钮颜色
#define TB_COLOR_ON     		WHITE       // 时基按钮颜色(激活态)
#define V_OFST_COLOR       		YELLOW      // 电压偏移按钮颜色
#define V_OFST_COLOR_ON    		WHITE       // 电压偏移按钮颜色(激活态)
#define V_UNIT_COLOR 			MAGENTA     // 电压单位按钮颜色
#define V_UNIT_COLOR_ON 		WHITE       // 电压单位按钮颜色(激活态)
#define TRIG_M_COLOR 			GBLUE       // 触发边沿按钮颜色
#define TRIG_M_COLOR_ON 		WHITE       // 触发边沿按钮颜色(激活态)
#define TRIG_L_COLOR    		BRRED       // 触发电平按钮颜色
#define TRIG_L_COLOR_ON 		WHITE       // 触发电平按钮颜色(激活态)
