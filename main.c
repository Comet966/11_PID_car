/*
 * Copyright (c) 2021, Texas Instruments Incorporated
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 *
 * *  Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 *
 * *  Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * *  Neither the name of Texas Instruments Incorporated nor the names of
 *    its contributors may be used to endorse or promote products derived
 *    from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE,
 * EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "ti_msp_dl_config.h"
#include "delay.h"
#include "oled.h"
#include <stdio.h>
#include "uart.h"
#include "key.h"
#include "motor.h"
#include "huidu.h"
#include "task.h"

int status = 0;
extern volatile float target_speed_1;
extern volatile float target_speed_2;
extern uint8_t huidu_value[];
extern volatile float speed_1;
extern volatile float speed_2;
extern volatile uint8_t open_loop_test;

// 开环测试给两个电机的固定占空比 (0~4000)
#define TEST_DUTY 1500

int main(void)
{
    SYSCFG_DL_init();
    OLED_Init();
    OLED_ColorTurn(0);//0正常显示，1 反色显示
    OLED_DisplayTurn(0);//0正常显示 1 屏幕翻转显示
    OLED_Clear();
    // NVIC_EnableIRQ(PRINT_INST_INT_IRQN);
    // NVIC_EnableIRQ(KEY_INT_IRQN);
    // 必须在 SYSCFG_DL_init() 之后：把 KEY9/KEY10 从下拉+上升沿中断改成上拉+轮询
    key_init();
    NVIC_EnableIRQ(GPIO_MULTIPLE_GPIOB_INT_IRQN);
    NVIC_EnableIRQ(DC_MOTOR_GPIOA_INT_IRQN);
    DL_ADC12_enableConversions(xuanniu_INST);
    DL_Timer_startCounter(SERVO_INST);
    DL_Timer_setCaptureCompareValue(SERVO_INST, 50, GPIO_SERVO_C1_IDX);
    motor_init(1);
    motor_init(2);
    // motor_set_duty(1, 2000);
    target_speed_1 = 0;
    target_speed_2 = 0;

    // === 闭环寻迹模式 ===
    open_loop_test = 0;

    // 顺序必须与 task_state_t 一致，少一项就会越界读
    static const char *state_name[] = {"IDLE", "LAUNCH", "RUN", "DIST", "STOP"};

    char uart_buf[64];
    char oled_buf[24];
    while (1) {
        // 灰度采样已收敛到 PID 中断里，主循环只读不采
        task_state_t st = task_get_state();
        uint32_t dist = motor_get_distance_mm();
        uint32_t ticks = task_get_elapsed_ticks();
        // 整数运算算出秒和百分秒，避免 sprintf 的 %f
        uint32_t sec = ticks / 100;
        uint32_t csec = ticks % 100;

        // UART: 状态 + 里程 + 灰度，方便回放定位
        sprintf(uart_buf, "%s D:%lu T:%lu.%02lu G:%d%d%d%d%d\n",
                state_name[st], (unsigned long)dist,
                (unsigned long)sec, (unsigned long)csec,
                huidu_value[0], huidu_value[1], huidu_value[2],
                huidu_value[3], huidu_value[4]);
        UART_send_string(DEBUG_INST, uart_buf);

        OLED_Clear();
        if (st == TASK_IDLE) {
            OLED_ShowString(0, 0,  (u8 *)"READY  KEY10:RST", 12);
            OLED_ShowString(0, 13, (u8 *)"KEY9 :LAP", 12);
            sprintf(oled_buf, "KEY3 :DIST %dmm", TARGET_DIST_MM);
            OLED_ShowString(0, 26, (u8 *)oled_buf, 12);
            sprintf(oled_buf, "LAST:%lumm", (unsigned long)task_get_last_dist_mm());
            OLED_ShowString(0, 39, (u8 *)oled_buf, 12);
        }
        else if (st == TASK_STOPPED) {
            OLED_ShowString(0, 0, (u8 *)"FINISH", 12);
            sprintf(oled_buf, "T:%lu.%02lus",
                    (unsigned long)sec, (unsigned long)csec);
            OLED_ShowString(0, 13, (u8 *)oled_buf, 12);
            sprintf(oled_buf, "D:%lumm", (unsigned long)dist);
            OLED_ShowString(0, 26, (u8 *)oled_buf, 12);
            OLED_ShowString(0, 39, (u8 *)"KEY9/KEY3: AGAIN", 12);
        }
        else {
            // 行驶中：状态 / 计时 / 灰度+里程 / 轮速
            sprintf(oled_buf, "%-6s T:%lu.%02lu",
                    state_name[st], (unsigned long)sec, (unsigned long)csec);
            OLED_ShowString(0, 0, (u8 *)oled_buf, 12);

            sprintf(oled_buf, "GR:%d%d%d%d%d D:%lu",
                    huidu_value[0], huidu_value[1], huidu_value[2],
                    huidu_value[3], huidu_value[4], (unsigned long)dist);
            OLED_ShowString(0, 13, (u8 *)oled_buf, 12);

            sprintf(oled_buf, "T1:%-4d T2:%-4d",
                    (int)target_speed_1, (int)target_speed_2);
            OLED_ShowString(0, 26, (u8 *)oled_buf, 12);

            sprintf(oled_buf, "S1:%-4d S2:%-4d",
                    (int)speed_1, (int)speed_2);
            OLED_ShowString(0, 39, (u8 *)oled_buf, 12);
        }
        OLED_Refresh();

        delay_ms(200);
        // 电机方向和占空比由 adjust_motor + DC_MOTOR_PID 在定时中断里控制
        // delay_ms(1000);
        // motor_set_direction(1, 1);
        
        // // 通知ADC开始采样
        // DL_ADC12_startConversion(xuanniu_INST);

        // //等Adc采样完
        // delay_ms(10);

        // // 获取ADC采样结果
        // uint16_t adc_result = DL_ADC12_getMemResult(xuanniu_INST, xuanniu_ADCMEM_0);
        // float_t adc_value = adc_result * xuanniu_ADCMEM_0_REF_VOLTAGE_V / 4096.0; // Assuming 12-bit ADC resolution
        
        // char oled_str[50];
        // sprintf(oled_str, "ADC: %.2f V", adc_value);
        // OLED_ShowString(0, 32, (u8 *)oled_str, 16);
        // OLED_Refresh();
        

        // if(status == 0){
        //     OLED_Clear();
        //     OLED_ShowString(0, 0, (u8 *)"status: 0", 16);
        //     OLED_Refresh();
        // } 
        // else if(status == 1){
        //     OLED_Clear();
        //     OLED_ShowString(0, 0, (u8 *)"status: 1", 16);
        //     OLED_Refresh();
        // }
        // else if(status == 2){
        //     OLED_Clear();
        //     OLED_ShowString(0, 0, (u8 *)"status: 2", 16);
        //     OLED_Refresh();
        // }
        

        // Toggle the LED every 500 ms
        // char oled_str[50];
        // int int_a = 20;
        // sprintf(oled_str, "Integer: %d", int_a);
        // OLED_ShowString(0, 46, (u8 *)oled_str, 16);
        // OLED_Refresh();
        

        // OLED_ShowString(0, 0, (u8 *)"Hello, TI!", 16);
        // OLED_Refresh();
        // delay_ms(500);
        // DL_GPIO_clearPins(LED_PORT, LED_LED0_PIN);
        // DL_GPIO_clearPins(LED_PORT, LED_LED1_PIN);
        // delay_ms(500);
        // DL_GPIO_setPins(LED_PORT, LED_LED0_PIN);
        // DL_GPIO_setPins(LED_PORT, LED_LED1_PIN);
        // UART_send_string(PRINT_INST, "hello, ti!\n");
    }
}
