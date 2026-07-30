#ifndef KEY_H
#define KEY_H

#include "ti_msp_dl_config.h"

// 外接按键 PA25，用于启动赛题4(定距行驶)。
// SysConfig 里没配这个引脚，完全由 key_init() 用驱动库初始化。
// PA25 是纯 GPIO：不占 ADC 通道、不碰板载 LED1(PA0)、不碰 BSL(PA18)、不碰 SWD(PA19/PA20)。
// 低电平有效，开内部上拉（裸按键直接接 GND 也能用）。
// 注意它在 GPIOA 上，和 KEY9/KEY10(GPIOB) 不同端口，所以 get_key_state 必须带端口参数。
#define KEY_S2_PORT      (GPIOA)
#define KEY_S2_PIN       (DL_GPIO_PIN_25)
#define KEY_S2_IOMUX     (IOMUX_PINCM55)

// 按键低电平有效(模块自带上拉)。SYSCFG_DL_init() 之后必须调用 key_init()
// 把 SysConfig 生成的下拉+上升沿中断改成上拉+轮询，并初始化 S2。
void key_init(void);

// 按下返回 1。三个按键分布在两个端口上，端口必须显式传入。
uint8_t get_key_state(GPIO_Regs *port, uint32_t key);

// 每 10ms 调一次，做消抖并产出按键事件
void key_scan(void);

extern volatile uint8_t key9_pressed;
extern volatile uint8_t key10_pressed;
extern volatile uint8_t key_s2_pressed;

#endif
