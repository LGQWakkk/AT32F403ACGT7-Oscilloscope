#pragma once
// 20251222 Wakkk
#include "system.h"
#include "i2c_application.h" // SDK提供的I2C驱动库

#define I2C_TIMEOUT                      	0xFFFFFFFF
#define I2Cx_SPEED                       	100000
#define I2Cx_ADDRESS                     	(0x70)
#define I2Cx_PORT                        	I2C1
#define I2Cx_CLK                         	CRM_I2C1_PERIPH_CLOCK
#define I2Cx_SCL_PIN                     	GPIO_PINS_6
#define I2Cx_SCL_GPIO_PORT               	GPIOB
#define I2Cx_SCL_GPIO_CLK                	CRM_GPIOB_PERIPH_CLOCK
#define I2Cx_SDA_PIN                     	GPIO_PINS_7
#define I2Cx_SDA_GPIO_PORT               	GPIOB
#define I2Cx_SDA_GPIO_CLK                	CRM_GPIOB_PERIPH_CLOCK

#define CTP_MAX_TOUCH 2 // 触摸芯片支持的最大触摸点数量

// 触摸芯片复位引脚电平控制
#define FT_RST_RESET()     gpio_bits_reset(CTP_RST_GPIO_PORT, CTP_RST_PIN)
#define FT_RST_SET()       gpio_bits_set(CTP_RST_GPIO_PORT, CTP_RST_PIN)
// 触摸芯片中断引脚电平读取(当有触摸点存在时为低电平)
#define FT_GET_INT()       gpio_input_data_bit_read(CTP_INT_GPIO_PORT, CTP_INT_PIN)

#define FT_DEV_MODE     0x00    // FT6336模式控制寄存器
#define FT_GEST_ID      0x01    // 手势ID寄存器
#define FT_TD_STATUS    0x02    // 触摸状态寄存器(触摸点数寄存器)

// 第一个触摸点相关寄存器
#define FT_TP1_REG 0X03 // 第一个触摸点数据地址
#define FT_P1_XH 0x03
#define FT_P1_XL 0x04
#define FT_P1_YH 0x05
#define FT_P1_YL 0x06
#define FT_P1_WEIGHT 0x07
#define FT_P1_MISC 0x08

// 第二个触摸点相关寄存器
#define FT_TP2_REG 0X09 // 第二个触摸点数据地址
#define FT_P2_XH 0x09
#define FT_P2_XL 0x0A
#define FT_P2_YH 0x0B
#define FT_P2_YL 0x0C
#define FT_P2_WEIGHT 0x0D
#define FT_P2_MISC 0x0E

#define FT_ID_G_CIPHER_MID      0x9F // 芯片代号（中字节） 默认值0x26
#define FT_ID_G_CIPHER_LOW      0xA0 // 芯片代号（低字节） 0x01: Ft6336G  0x02: Ft6336U 
#define	FT_ID_G_LIB_VERSION     0xA1 // 版本		
#define FT_ID_G_CIPHER_HIGH     0xA3 // 芯片代号（高字节） 默认0x64 
#define FT_ID_G_MODE            0xA4 // FT6636中断模式控制寄存器
#define FT_ID_G_FOCALTECH_ID    0xA8 // VENDOR ID 默认值为0x11
#define FT_ID_G_THGROUP         0x80 // 触摸有效值设置寄存器

void i2cInit(void);
void i2c_lowlevel_init(i2c_handle_type* hi2c);
bool ft6336Init(void);
uint8_t ft6336Scan(void);
void updateVirtualButtonState(void);
void touchUpdate(void);
uint8_t getOscModeVirtualButtonState(uint8_t index);
void setOscModeVirtualButtonState(uint8_t index, uint8_t state);
uint8_t getGeneralModeVirtualButtonState(uint8_t index);
void setGeneralModeVirtualButtonState(uint8_t index, uint8_t state);
uint8_t getSignalGeneratorModeVirtualButtonState(uint8_t index);
void setSignalGeneratorModeVirtualButtonState(uint8_t index, uint8_t state);

// 虚拟按键数量
#define OSC_MODE_VIRTUAL_BUTTON_NUM 5       // 示波器模式下触摸按键数量
#define SG_MODE_VIRTUAL_BUTTON_NUM  3       // 信号发生器模式下触摸按键数量
#define GENERAL_MODE_VIRTUAL_BUTTON_NUM 2   // 两种模式下均存在的触摸按键数量
// 虚拟按键状态定义
#define VIRTUAL_BUTTON_STATE_OFF 0 // 触摸按键处于未激活状态
#define VIRTUAL_BUTTON_STATE_ON 1  // 触摸按键处于激活状态
// 虚拟按键尺寸定义格式
#define VIRTUAL_BUTTON_X_START	0 // 触摸按键起始X坐标
#define VIRTUAL_BUTTON_Y_START	1 // 触摸按键起始Y坐标
#define VIRTUAL_BUTTON_X_SIZE	2 // 触摸按键宽度
#define VIRTUAL_BUTTON_Y_SIZE	3 // 触摸按键高度
// 虚拟按键索引-OSC MODE
#define VIRTUAL_BUTTON_TB 0     // 水平时基调整
#define VIRTUAL_BUTTON_V_OFST 1 // 垂直电压偏移调整
#define VIRTUAL_BUTTON_V_UNIT 2 // 垂直电压档位调整
#define VIRTUAL_BUTTON_TRIG_M 3 // 触发边沿调整
#define VIRTUAL_BUTTON_TRIG_L 4 // 触发电平调整
// 虚拟按键索引-SG MODE
#define VIRTUAL_BUTTON_FREQ 0   // 输出信号频率设置
#define VIRTUAL_BUTTON_VPP 1    // 输出信号峰峰值设置
#define VIRTUAL_BUTTON_DC 2     // 输出信号直流分量设置
// 虚拟按键索引-GENERAL MODE
#define VIRTUAL_BUTTON_MODE 0       // 工作模式切换: 示波器/信号发生器
#define VIRTUAL_BUTTON_RUN_STOP 1   // 运行/停止

// 20251212 3.5寸 LCD显示屏触摸芯片驱动适配
// 触摸芯片型号: FT6336U
// 数据手册中相关:
// supports single point and gesture touch or two points
// Self-Capacitive Sensing Techniques support single point touch and gesture or two point touch
// Absolute X and Y coordinates or gesture
// 1 point and gestures / 2 points supported
// Auto-calibration: Insensitive to Capacitance and Environmental Variations
// Report Rate: Up to 100Hz
// High efficient power management with 3 Operating Modes
//  -Active Mode
//  -Monitor Mode
//  -Hibernation Mode

// 各种工作模式说明:
// Active Mode
// In this mode, FT6336U actively scans the panel. 
// The default scan rate is 60 frames per second. 
// The host processor can configure FT6336U to speed up or to slow down.

// Monitor Mode
// In this mode, FT6336U scans the panel at a reduced speed. 
// The default scan rate is 25 frames per second and the host processor can increase or decrease this rate. 
// When in this mode, most algorithms are stopped. 
// A simpler algorithm is being executed to determine if there is a touch or not. When a touch is detected, FT6336U shall enter the Active mode immediately to acquire the touch information quickly. 
// During this mode, the serial port is closed and no data shall be transferred with the host processor.

// Hibernation Mode
// In this mode, the chip is set in a power down mode. It shall respond to the “RESET” or “Wakeup” signal from the host processor. The
// chip therefore consumes very little current, which help prolong the standby time for the portable devices.

// 关于INT和RESET引脚:
// The interrupt signal (/INT)
// is used for FT6336U to inform the host that data are ready for the host to receive. 
// The RSTN signal is used for the host to reset FT6336U. After resetting, FT6336U shall enter the Active mode.
// INT引脚有效电平为低电平，芯片会产生一个长度为0.5ms~1ms的低电平脉冲
// RSTN引脚 低电平复位 低电平脉宽长度应大于等于1ms

// I2C1
// SCL: PB6
// SDA: PB7
