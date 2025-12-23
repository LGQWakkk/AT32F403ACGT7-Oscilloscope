// 20251222 Wakkk
#include "analog.h"
#include "serial.h"
#include <math.h>

static uint16_t dacOutputSignalDmaBuffer[DAC_OUTPUT_SIGNAL_BUFFER_LEN]; // 输出信号缓存
static uint16_t dacOutputSignalLen = 128; // 当前DAC输出信号有效分辨率(长度)
uint16_t dacAllSignalBuffer[SIGNAL_TYPE_NUM][DAC_OUTPUT_SIGNAL_BUFFER_LEN]; // 所有信号缓存
__IO uint16_t adcBuffer[ADC_SINGLE_SHOT_LEN]; // ADC DMA 接收缓存
__IO uint16_t knobAdcValue; // ADC 旋钮输入数值
__IO uint16_t lastKnobAdcValue; // 上一次更新之后的ADC旋钮输入数值

// 将指定位置的波形数据复制到DMA输出Buffer中
void updateSignalOutputDmaBuffer(uint16_t *buffer, uint16_t len)
{
    if(len != dacOutputSignalLen)return; // 长度不匹配不更新
    for(int i = 0; i < len; i++){
        dacOutputSignalDmaBuffer[i] = buffer[i];
    }
}

// 将DMA Buffer中的波形数据下载
void downloadDmaOutputSignal(uint16_t *buffer, uint16_t len)
{
    if(len != dacOutputSignalLen)return; // 长度不匹配不更新
    for(int i = 0; i < len; i++){
        buffer[i] = dacOutputSignalDmaBuffer[i];
    }
}

// 将所有类型型号计算加载到Buffer
void updateAllSignalBuffer(uint16_t vpp, uint16_t dc)
{
    setSignalOutputLen(128);
    dacGenSineWave(dc, vpp);
    downloadDmaOutputSignal(dacAllSignalBuffer[SIGNAL_SINE], dacOutputSignalLen);
    dacGenSquareWave(dc, vpp);
    downloadDmaOutputSignal(dacAllSignalBuffer[SIGNAL_SQUARE], dacOutputSignalLen);
    dacGenTriangleWave(dc, vpp);
    downloadDmaOutputSignal(dacAllSignalBuffer[SIGNAL_TRIANGLE], dacOutputSignalLen);
    dacGenSawtoothWave(dc, vpp);
    downloadDmaOutputSignal(dacAllSignalBuffer[SIGNAL_SAWTOOTH], dacOutputSignalLen);
    dacGenInverseSawtoothWave(dc, vpp);
    downloadDmaOutputSignal(dacAllSignalBuffer[SIGNAL_INVERSE_SAWTOOTH], dacOutputSignalLen);
}

/**
 * @brief 内部辅助函数：限制数值在0~4095范围内
 * @param val 待限制的数值
 * @return 钳位后的合法值
 */
static uint16_t dac_clamp_value(int32_t val)
{
    if(val > (int32_t)DAC_MAX_VALUE){
        return (uint16_t)DAC_MAX_VALUE;
    }else if(val < 0){
        return 0;
    }else{
        return (uint16_t)val;
    }
}

/**
 * @brief 生成正弦波（DC偏置+峰峰值，数值范围0~4095）
 * @param dc_val 直流偏置值（0~4095）
 * @param vpp_val 峰峰值（0~4095），实际幅值为vpp_val/2
 * @note 正弦波公式：y = DC + (Vpp/2)*sin(2πn/Len)，保证无削波
 */
void dacGenSineWave(uint16_t dc_val, uint16_t vpp_val)
{
    // 参数合法性检查：长度合法 + DC偏置合法 + 峰峰值合法
    if (dacOutputSignalLen == 0 || dacOutputSignalLen > DAC_OUTPUT_SIGNAL_BUFFER_LEN ||
        dc_val > DAC_MAX_VALUE || vpp_val > DAC_MAX_VALUE)
        return;

    // 计算有效幅值（Vpp/2），并限制幅值避免超出0~4095范围
    uint32_t amplitude = (uint32_t)vpp_val / 2; // 计算单向幅值
    // 最大允许幅值 = min(DC偏置, 4095-DC偏置)，防止上溢/下溢
    uint32_t max_amplitude = (dc_val < (DAC_MAX_VALUE - dc_val)) ? dc_val : (DAC_MAX_VALUE - dc_val);
    amplitude = (amplitude > max_amplitude) ? max_amplitude : amplitude;

    float phase_step = 2 * M_PI / dacOutputSignalLen; // 每个采样点的相位步进
    float phase = 0.0f;

    for(uint16_t i = 0; i < dacOutputSignalLen; i++){
        // 计算正弦值[-1~1] 转换为实际数值偏移
        float sin_val = sin(phase);
        int32_t offset = (int32_t)(amplitude * sin_val + 0.5f); // +0.5f四舍五入
        // 最终值 = DC偏置 + 偏移，钳位后存入缓存
        dacOutputSignalDmaBuffer[i] = dac_clamp_value((uint32_t)dc_val + offset);
        phase += phase_step;
        if(phase > 2 * M_PI) phase -= 2 * M_PI; // 防止相位溢出
    }
}

/**
 * @brief 生成方波（DC偏置+峰峰值，数值范围0~4095）
 * @param dc_val 直流偏置值（0~4095）
 * @param vpp_val 峰峰值（0~4095）
 * @note 占空比50%，高电平=DC+Vpp/2，低电平=DC-Vpp/2，保证无削波
 */
void dacGenSquareWave(uint16_t dc_val, uint16_t vpp_val)
{
    if (dacOutputSignalLen == 0 || dacOutputSignalLen > DAC_OUTPUT_SIGNAL_BUFFER_LEN ||
        dc_val > DAC_MAX_VALUE || vpp_val > DAC_MAX_VALUE)
        return;

    // 计算高低电平值，保证在0~4095范围内
    uint32_t half_vpp = (uint32_t)vpp_val / 2; // 计算单向幅值
    uint16_t high_val = dac_clamp_value((uint32_t)dc_val + half_vpp); // 高电平数值
    uint16_t low_val = dac_clamp_value((uint32_t)dc_val - half_vpp); // 低电平数值

    uint16_t half_len = dacOutputSignalLen / 2; // 50%占空比分界
    for(uint16_t i = 0; i < dacOutputSignalLen; i++){
        dacOutputSignalDmaBuffer[i] = (i < half_len) ? high_val : low_val;
    }
    // 奇数长度时，最后一位补低电平(保证周期完整性)
    if(dacOutputSignalLen % 2 != 0)
        dacOutputSignalDmaBuffer[dacOutputSignalLen - 1] = low_val;
}

/**
 * @brief 生成三角波（DC偏置+峰峰值，数值范围0~4095）
 * @param dc_val 直流偏置值（0~4095）
 * @param vpp_val 峰峰值（0~4095）
 * @note 线性上升→DC+Vpp/2，再线性下降→DC-Vpp/2，对称三角波
 */
void dacGenTriangleWave(int32_t dc_val, int32_t vpp_val)
{
    if (dacOutputSignalLen == 0 || dacOutputSignalLen > DAC_OUTPUT_SIGNAL_BUFFER_LEN ||
        dc_val > DAC_MAX_VALUE || vpp_val > DAC_MAX_VALUE)
        return;

    // 计算最大/最小幅值（DC±Vpp/2），钳位防止溢出
    int32_t half_vpp = vpp_val / 2;
    int32_t max_val = dac_clamp_value(dc_val + half_vpp);
    int32_t min_val = dac_clamp_value(dc_val - half_vpp);

    int32_t half_len = dacOutputSignalLen / 2;
    // 上升沿/下降沿步进值
    int32_t step_up = (max_val > min_val) ? (max_val - min_val) / half_len : 0;
    int32_t step_down = (max_val > min_val) ? (max_val - min_val) / (dacOutputSignalLen - half_len) : 0;

    // 上升沿：min_val → max_val
    int32_t val = min_val;
    for(uint16_t i = 0; i < half_len; i++){
        dacOutputSignalDmaBuffer[i] = dac_clamp_value(val);
        val += step_up;
        if (val > max_val) val = max_val;
    }

    // 下降沿：max_val → min_val
    val = max_val;
    for(uint16_t i = half_len; i < dacOutputSignalLen; i++){
        dacOutputSignalDmaBuffer[i] = dac_clamp_value(val);
        val -= step_down;
        if (val < min_val) val = min_val;
    }
}

/**
 * @brief 生成正锯齿波（DC偏置+峰峰值，数值范围0~4095）
 * @param dc_val 直流偏置值（0~4095）
 * @param vpp_val 峰峰值（0~4095）
 * @note 线性上升→DC+Vpp/2，立即回落到DC-Vpp/2
 */
void dacGenSawtoothWave(uint16_t dc_val, uint16_t vpp_val)
{
    if (dacOutputSignalLen == 0 || dacOutputSignalLen > DAC_OUTPUT_SIGNAL_BUFFER_LEN ||
        dc_val > DAC_MAX_VALUE || vpp_val > DAC_MAX_VALUE)
        return;

    // 计算最大/最小幅值
    uint32_t half_vpp = (uint32_t)vpp_val / 2;
    uint16_t max_val = dac_clamp_value((uint32_t)dc_val + half_vpp);
    uint16_t min_val = dac_clamp_value((uint32_t)dc_val - half_vpp);

    // 步进值（保证线性上升）
    uint32_t step = (max_val > min_val) ? ((uint32_t)max_val - min_val) / dacOutputSignalLen : 0;
    uint32_t val = min_val;

    for(uint16_t i = 0; i < dacOutputSignalLen; i++){
        dacOutputSignalDmaBuffer[i] = dac_clamp_value(val);
        val += step;
        if (val > max_val) val = max_val;
    }
    // 最后一位强制设为max_val（保证周期完整性）
    dacOutputSignalDmaBuffer[dacOutputSignalLen - 1] = max_val;
}

/**
 * @brief 生成反锯齿波（DC偏置+峰峰值，数值范围0~4095）
 * @param dc_val 直流偏置值（0~4095）
 * @param vpp_val 峰峰值（0~4095）
 * @note 线性下降→DC-Vpp/2，立即回升到DC+Vpp/2
 */
void dacGenInverseSawtoothWave(uint16_t dc_val, uint16_t vpp_val)
{
    if(dacOutputSignalLen == 0 || dacOutputSignalLen > DAC_OUTPUT_SIGNAL_BUFFER_LEN ||
        dc_val > DAC_MAX_VALUE || vpp_val > DAC_MAX_VALUE)
        return;

    // 计算最大/最小幅值
    uint32_t half_vpp = (uint32_t)vpp_val / 2;
    uint16_t max_val = dac_clamp_value((uint32_t)dc_val + half_vpp);
    uint16_t min_val = dac_clamp_value((uint32_t)dc_val - half_vpp);

    // 步进值（保证线性下降）
    uint32_t step = (max_val > min_val) ? ((uint32_t)max_val - min_val) / dacOutputSignalLen : 0;
    uint32_t val = max_val;

    for(uint16_t i = 0; i < dacOutputSignalLen; i++){
        dacOutputSignalDmaBuffer[i] = dac_clamp_value(val);
        val -= step;
        if (val < min_val) val = min_val;
    }
    // 最后一位强制设为min_val（保证周期完整性）
    dacOutputSignalDmaBuffer[dacOutputSignalLen - 1] = min_val;
}

// 更新信号输出分辨率
void setSignalOutputLen(uint16_t len)
{
    if(len > DAC_OUTPUT_SIGNAL_BUFFER_LEN)len = DAC_OUTPUT_SIGNAL_BUFFER_LEN;
    dacOutputSignalLen = len;
}

// 获取当前信号输出分辨率
uint16_t getSignalOutputLen(void)
{
    return dacOutputSignalLen;
}

// 停止信号输出
void signalOutputStop(void)
{
    dma_channel_enable(DAC_DMA_CHANNEL, FALSE);
}

// DAC信号输出更新(支持重复启动 例如需要更换信号分辨率长度时)
void signalOutputUpdate(void)
{
    dma_channel_enable(DAC_DMA_CHANNEL, FALSE);
    wk_dma_channel_config(DAC_DMA_CHANNEL, 
            (uint32_t)DAC1_12BIT_RIGHT, // 目标寄存器地址 根据DAC使用情况修改
            (uint32_t)dacOutputSignalDmaBuffer, // 信号波形数据
            dacOutputSignalLen); // 信号分辨率长度
    dma_channel_enable(DAC_DMA_CHANNEL, TRUE);
}

// 启动单次转换
void signalCaptureStart(void)
{
    dma_channel_enable(ADC1_DMA_CHANNEL, FALSE); // 停止转换
    wk_dma_channel_config(ADC1_DMA_CHANNEL, 
            (uint32_t)&(ADC1->odt), // ADC1 DATA OUTPUT
            (uint32_t)adcBuffer, 
            ADC_SINGLE_SHOT_LEN);
    dma_channel_enable(ADC1_DMA_CHANNEL, TRUE);
    // while(dma_flag_get(DMA1_FDT2_FLAG) == RESET); // 阻塞等待转换完毕 这个阻塞好像没有生效
}

// 设置程控放大器增益档位
// 当前档位范围0-7共8档
void updateAmplifierGain(uint8_t gain)
{
    if(gain > 7)gain = 0;
    if(gain & 0x01) AD_S0_HIGH();
    else AD_S0_LOW();
    if(gain & 0x02) AD_S1_HIGH();
    else AD_S1_LOW();
    if(gain & 0x04) AD_S2_HIGH();
    else AD_S2_LOW();
}

// 将原始ADC输入数值转换为原始前端输入原始电压
float adcValueToRawVolt(uint16_t adcValue)
{
    // 若按照这个系数来计算 则实际前端可采样电压输入范围为: -12.5V~20.5V
    return ((float)adcValue / 4096.0f * 3.3f - ADC_FRONTEND_OFFSET)*ADC_FRONTEND_GAIN; // 原始前端输入电压
}

// 将原始前端输入电压转换为ADC数值
uint16_t rawVoltToAdcValue(float rawVolt)
{
    return (uint16_t)((rawVolt/ADC_FRONTEND_GAIN + ADC_FRONTEND_OFFSET) / 3.3f * 4096.0f);
}

// 寻找触发位置索引
// triggerLevelU16: 原始ADC数值触发电平
// threshold: 单向触发阈值(原始ADC数值)
// triggerMode: 触发模式(0:上升沿触发, 1:下降沿触发)
// 返回值: 触发位置索引（-1表示未找到触发点）
#define TRIGGER_ADC_VALUE_MIN 		100 	// 触发电平最小值(原始ADC数值)
#define TRIGGER_ADC_VALUE_MAX 		3995 	// 触发电平最大值(原始ADC数值)
#define TRIGGER_ADC_THRESHOLD_MAX 	100 	// 触发阈值最大值(原始ADC数值)
int32_t findTriggerIndex(uint16_t triggerLevelU16, uint16_t threshold, uint8_t triggerMode)
{
    // 1. 输入参数合法性修正
    if(triggerLevelU16 < TRIGGER_ADC_VALUE_MIN) triggerLevelU16 = TRIGGER_ADC_VALUE_MIN;
    if(triggerLevelU16 > TRIGGER_ADC_VALUE_MAX) triggerLevelU16 = TRIGGER_ADC_VALUE_MAX;
    if(threshold > TRIGGER_ADC_THRESHOLD_MAX)   threshold = TRIGGER_ADC_THRESHOLD_MAX;

    // 计算触发判定区间（防抖用）
    // 上升沿：有效触发 = 从低于(触发电平) 穿越到 高于(触发电平 - 阈值) → 适配慢斜率
    // 下降沿：有效触发 = 从高于(触发电平) 穿越到 低于(触发电平 + 阈值)
    uint16_t triggerLowerBound = triggerLevelU16 - threshold;
    uint16_t triggerUpperBound = triggerLevelU16 + threshold;

    // 标记：是否进入触发电平的"待触发区间"
    uint8_t waitTrigger = 0;

    // 2. 遍历采样数据寻找触发点（适配慢斜率信号）
    for(uint16_t i = 0; i < ADC_SINGLE_SHOT_LEN; i++){
        uint16_t currVal = adcBuffer[i];
        if(triggerMode == 0){ // 上升沿触发
            // 步骤1：先进入"待触发区"
            if(!waitTrigger && currVal < triggerLowerBound){
                waitTrigger = 1; // 标记进入待触发状态
            }
            // 步骤2：待触发状态下，检测到穿越触发电平
            else if(waitTrigger && currVal >= triggerLowerBound && currVal >= triggerLevelU16){
                return (int32_t)i; // 满足：从触发电平下方 → 穿越到触发电平（及以上），且在防抖区间内
            }
            // 异常重置：若信号又跌回阈值以下，重新等待
            else if(waitTrigger && currVal < triggerLowerBound){
                waitTrigger = 0;
            }
        }else{ // 下降沿触发
            // 步骤1：先进入"待触发区"
            if(!waitTrigger && currVal > triggerUpperBound){
                waitTrigger = 1; // 标记进入待触发状态
            }
            // 步骤2：待触发状态下，检测到穿越触发电平
            else if(waitTrigger && currVal <= triggerUpperBound && currVal <= triggerLevelU16){
                return (int32_t)i; // 满足：从触发电平上方 → 穿越到触发电平（及以下），且在防抖区间内
            }
            // 异常重置：若信号又涨回阈值以上，重新等待
            else if(waitTrigger && currVal > triggerUpperBound){
                waitTrigger = 0;
            }
        }
    }
    return -1; // 3. 未找到触发点
}

// 阻塞读取旋钮ADC输入数值
// 20251222 增加阈值处理 防止ADC测量抖动导致屏幕需高频刷新问题
#define KNOB_ADC_THRESHOLD 5 // 当ADC原始数值变化超过这个数值时 更新旋钮数值
void knobAdcUpdatePoll(void)
{
    adc_ordinary_software_trigger_enable(ADC2, TRUE); // 软件触发启动转换
    while(adc_flag_get(ADC2, ADC_CCE_FLAG) == RESET); // 等待单通道转换完毕
    uint16_t tmp = adc_ordinary_conversion_data_get(ADC2);
    int diff = abs(tmp - lastKnobAdcValue);
    if(diff > KNOB_ADC_THRESHOLD){
        lastKnobAdcValue = tmp;
        knobAdcValue = tmp;
    }
}

// 获取上一次更新之后ADC旋钮归一化输入值
float getKnobNorm(void)
{
    return ((float)knobAdcValue/4096.0f);
}
