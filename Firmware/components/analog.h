#pragma once
// 20251222 Wakkk
#include "system.h"

#define ADC_FRONTEND_OFFSET (1.25f)     // 前端输入电压偏移量(可能需要根据实际硬件校准)
#define ADC_FRONTEND_GAIN (10.0f)       // 前端输入电压缩小倍数(可能需要根据实际硬件校准)
#define ADC_SINGLE_SHOT_LEN 2048        // 单次连续转换长度
extern __IO uint16_t adcBuffer[ADC_SINGLE_SHOT_LEN]; // ADC DMA缓存

#define M_PI 3.14159265358979323846f
#define DAC_OUTPUT_SIGNAL_BUFFER_LEN    128     // 输出信号长度(MAX)
#define DAC_MAX_VALUE                   4095U   // 12位DAC最大值

#define SIGNAL_TYPE_NUM 6           // 信号输出类型数量
#define SIGNAL_NONE 0               // 无信号输出
#define SIGNAL_SINE 1               // 正弦波
#define SIGNAL_SQUARE 2             // 方波
#define SIGNAL_TRIANGLE 3           // 三角波
#define SIGNAL_SAWTOOTH 4           // 锯齿波
#define SIGNAL_INVERSE_SAWTOOTH 5   // 反锯齿波

#define SG_MIN_FREQ 100         // 100Hz 信号发生器最小输出频率
#define SG_MAX_FREQ 50000       // 50KHz 信号发生器最大输出频率
#define SG_DEFAULT_FREQ 1000    // 1KHz 信号发生器默认输出频率

// 程控放大器选通引脚(Discard)
#define AD_S0_HIGH()    gpio_bits_set(AD_S0_GPIO_PORT, AD_S0_PIN)
#define AD_S0_LOW()     gpio_bits_reset(AD_S0_GPIO_PORT, AD_S0_PIN)
#define AD_S1_HIGH()    gpio_bits_set(AD_S1_GPIO_PORT, AD_S1_PIN)
#define AD_S1_LOW()     gpio_bits_reset(AD_S1_GPIO_PORT, AD_S1_PIN)
#define AD_S2_HIGH()    gpio_bits_set(AD_S2_GPIO_PORT, AD_S2_PIN)
#define AD_S2_LOW()     gpio_bits_reset(AD_S2_GPIO_PORT, AD_S2_PIN)
void updateAmplifierGain(uint8_t gain); // 程控放大器增益设置(Discard)

void knobAdcUpdatePoll(void);
float getKnobNorm(void);
void signalCaptureStart(void);
float adcValueToRawVolt(uint16_t adcValue);
uint16_t rawVoltToAdcValue(float rawVolt);
int32_t findTriggerIndex(uint16_t triggerLevelU16, uint16_t threshold, uint8_t triggerMode);
void dacGenSineWave(uint16_t dc_val, uint16_t vpp_val);
void dacGenSquareWave(uint16_t dc_val, uint16_t vpp_val);
void dacGenTriangleWave(int32_t dc_val, int32_t vpp_val);
void dacGenSawtoothWave(uint16_t dc_val, uint16_t vpp_val);
void dacGenInverseSawtoothWave(uint16_t dc_val, uint16_t vpp_val);
void signalOutputUpdate(void);
void signalOutputStop(void);
void setSignalOutputLen(uint16_t len);
void updateSignalOutputDmaBuffer(uint16_t *buffer, uint16_t len);
void downloadDmaOutputSignal(uint16_t *buffer, uint16_t len);
void updateAllSignalBuffer(uint16_t vpp, uint16_t dc);
uint16_t getSignalOutputLen(void);
