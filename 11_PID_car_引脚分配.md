# 11_PID_car 引脚分配总结

- **器件**：MSPM0G3507（MSPM0G350X），封装 LQFP-64 (PM)，板卡 LP-MSPM0G3507
- **SDK**：mspm0_sdk 2.10.00.04，SysConfig 1.26.2
- **配置来源**：`empty.syscfg` / `Debug/ti_msp_dl_config.h`
- **时钟**：HFXT 外部 40 MHz 晶振 → SYSPLL（QDIV ×5，UDIV ÷2）→ **CPUCLK = 80 MHz**

> 封装引脚号由 IOMUX PINCM 换算得到（pin = ((PINCM + 34) mod 64) + 1），已与板级文档的 PA10/PA11 对照验证。

---

## 一、总览表（按引脚排序）

| MCU 引脚 | 封装脚 | PINCM | 所属分组 | 信号名 | 方向/功能 |
| --- | --- | --- | --- | --- | --- |
| PA2  | 42 | 7  | HUIDU | R2 | 输入，灰度最右 |
| PA5  | 45 | 10 | SYSCTL | HFXIN | 40 MHz 晶振输入 |
| PA6  | 46 | 11 | SYSCTL | HFXOUT | 40 MHz 晶振输出 |
| PA7  | 49 | 14 | DC_MOTOR | BIN1 | 输出，电机 B 方向 1 |
| PA8  | 54 | 19 | DC_MOTOR | AIN2 | 输出，电机 A 方向 2 |
| PA9  | 55 | 20 | DC_MOTOR | AIN1 | 输出，电机 A 方向 1 |
| PA10 | 56 | 21 | DEBUG (UART0) | TX | 串口发送（XDS110 背通道） |
| PA11 | 57 | 22 | DEBUG (UART0) | RX | 串口接收（XDS110 背通道） |
| PA12 | 5  | 34 | PWMAB (TIMG0) | CCP0 | 电机 A PWM 输出 |
| PA13 | 6  | 35 | PWMAB (TIMG0) | CCP1 | 电机 B PWM 输出 |
| PA14 | 7  | 36 | LED | LED0 | 输出 |
| PA15 | 8  | 37 | LED | LED1 | 输出 |
| PA16 | 9  | 38 | xuanniu (ADC1) | ADC1_CH1 | 模拟输入，旋钮电位器 |
| PA17 | 10 | 39 | HUIDU | L2 | 输入，灰度最左 |
| PA19 | 12 | 41 | DEBUGSS | SWDIO | 调试数据 |
| PA20 | 13 | 42 | DEBUGSS | SWCLK | 调试时钟 |
| PA21 | 17 | 46 | DC_MOTOR | AA | 输入+中断（上升沿），电机 A 编码器 |
| PA22 | 18 | 47 | DC_MOTOR | AB | 输入，电机 A 编码器 B 相 |
| PA23 | 24 | 53 | VREF | VREF+ | 基准输出 2.5 V |
| PA24 | 25 | 54 | HUIDU | R1 | 输入 |
| PA27 | 31 | 60 | SERVO (TIMG7) | CCP1 | 舵机 PWM 输出 |
| PB2  | 50 | 15 | OLED (I2C1) | SCL | 内部上拉 |
| PB3  | 51 | 16 | OLED (I2C1) | SDA | 内部上拉 |
| PB6  | 58 | 23 | KEY | KEY9 | 输入+中断（上升沿，下拉） |
| PB7  | 59 | 24 | KEY | KEY10 | 输入+中断（上升沿，下拉） |
| PB8  | 60 | 25 | HUIDU | L1 | 输入 |
| PB9  | 61 | 26 | HUIDU | M | 输入，灰度中间 |
| PB18 | 15 | 44 | DC_MOTOR | BIN2 | 输出，电机 B 方向 2 |
| PB19 | 16 | 45 | DC_MOTOR | BA | 输入+中断（上升沿，下拉），电机 B 编码器 |
| PB20 | 19 | 48 | DC_MOTOR | BB | 输入，电机 B 编码器 B 相 |
| PB24 | 23 | 52 | DC_MOTOR | STBY | 输出，TB6612 使能 |

---

## 二、按功能模块

### 1. 电机驱动 DC_MOTOR（TB6612 类驱动）

| 信号 | 引脚 | 说明 |
| --- | --- | --- |
| STBY | PB24 | 驱动芯片待机/使能，初始化时置高 |
| AIN1 / AIN2 | PA9 / PA8 | 电机 1 方向控制 |
| BIN1 / BIN2 | PA7 / PB18 | 电机 2 方向控制 |
| PWMA | PA12 (TIMG0 CCP0) | 电机 1 调速 |
| PWMB | PA13 (TIMG0 CCP1) | 电机 2 调速 |

方向逻辑（`motor.c`）：`0`=双高刹车，`1`=IN1 高 IN2 低正转，`2`=反转。

### 2. 编码器 / 测速

| 信号 | 引脚 | 中断 |
| --- | --- | --- |
| 电机 1 A 相 | PA21 | GPIOA 中断，上升沿，下拉 → `counter_1_A++` |
| 电机 1 B 相 | PA22 | 仅输入（未开中断） |
| 电机 2 A 相 | PB19 | GPIOB 中断，上升沿，下拉 → `counter_2_A++` |
| 电机 2 B 相 | PB20 | 仅输入（未开中断） |

两组中断都走 `GROUP1_IRQHandler`（`key.c`），main 里分别使能 `DC_MOTOR_GPIOA_INT_IRQN` 与 `GPIO_MULTIPLE_GPIOB_INT_IRQN`。

### 3. PWM / 定时器

| 实例 | 定时器 | 参数 | 引脚 |
| --- | --- | --- | --- |
| PWMAB | TIMG0 | 时钟 40 MHz，计数 4000（占空比上限限幅 4000） | PA12 / PA13 |
| SERVO | TIMG7 | 时钟 100 kHz（÷8 + 预分频 100），计数 2000，初始占空 7.5% | PA27 |
| MOTOR_PID | TIMA0 | 周期 10 ms，LOAD 中断，装载值 7999 | 无引脚（纯定时） |

`MOTOR_PID_INST_IRQHandler` 每 10 ms 执行：巡线判断 `adjust_motor()` → 测速 → 双电机 PI 调节（kp=0.5、ki=0.4）。

### 4. 灰度巡线 HUIDU（5 路数字输入）

从左到右：

| 位序 | 信号 | 引脚 |
| --- | --- | --- |
| [0] | L2 | PA17 |
| [1] | L1 | PB8 |
| [2] | M  | PB9 |
| [3] | R1 | PA24 |
| [4] | R2 | PA2 |

### 5. OLED（I2C1）

| 信号 | 引脚 |
| --- | --- |
| SCL | PB2 |
| SDA | PB3 |

总线速率 100 kHz，控制器模式，SDA/SCL 均使能内部上拉；数字滤波 1 时钟，RX/TX FIFO 触发 8/7 字节。

### 6. 串口 DEBUG（UART0）

| 信号 | 引脚 |
| --- | --- |
| TX | PA10 |
| RX | PA11 |

115200 8N1，使能 RX 中断，时钟 40 MHz。这是 LaunchPad 的 XDS110 背通道串口（跳线 J21/J22 默认接调试器），可直接用 USB 虚拟串口查看输出。

### 7. ADC / 基准

| 项 | 配置 |
| --- | --- |
| 实例 | ADC1，MEM0，通道 `DL_ADC12_INPUT_CHAN_1` |
| 引脚 | PA16（旋钮 `xuanniu`） |
| 参考 | VREF 内部 2.5 V，VREF+ 输出在 PA23 |
| 模式 | 重复采样（repeatMode） |

### 8. LED / 按键

| 信号 | 引脚 | 配置 |
| --- | --- | --- |
| LED0 | PA14 | 输出（外接，非板载 LED1/PA0） |
| LED1 | PA15 | 输出 |
| KEY9 | PB6 | 输入，下拉，上升沿中断 → `status` 加一 |
| KEY10 | PB7 | 输入，下拉，上升沿中断 → `status` 减一 |

### 9. 调试口

PA19 = SWDIO，PA20 = SWCLK（J101 13:14 / 15:16 默认接 XDS110）。

---

## 三、与 LaunchPad 板载资源的冲突点（用外接硬件时要留意）

1. **PB24（STBY）** 同时是板载热敏电阻的 ADC0 通道 5 节点（跳线 J9）、BoosterPack 6 脚。作为输出用时会驱动该节点，热敏功能不可用。
2. **PA22（编码器 AB）** 板载光敏电路 OPA0_OUT 经 J16 接到此脚，BoosterPack 24 脚。建议**拔掉 J16**，否则光敏电路会影响编码器读数。
3. **PA27（舵机 PWM）** 经 J17 接光敏 OPA0_IN0-，BoosterPack 8 脚。建议**拔掉 J17**。
4. **PA16（旋钮 ADC）** BoosterPack 29 脚，由 J15 选择（默认 PA16），保持默认即可。
5. **PA10/PA11（串口）** J21/J22 默认走 XDS110，此时 BoosterPack 33/34 脚不能另作它用。
6. **PA15（LED1）** 同时是 DAC 输出脚/BoosterPack 30 脚；PA14 为 BoosterPack 7 脚附近区域，接外部 LED 时注意不要与扩展板抢用。
7. **PA5/PA6** 被 40 MHz 晶振（Y2）占用，不可作 GPIO——本项目 80 MHz 主频依赖它。
8. **PB6/PB7（按键）** 分别是 BoosterPack 13/14 脚（SPI1 CS/MISO），接扩展板时会冲突。

---

## 四、引脚占用统计

- GPIOA：PA2、PA5、PA6、PA7、PA8、PA9、PA10、PA11、PA12、PA13、PA14、PA15、PA16、PA17、PA19、PA20、PA21、PA22、PA23、PA24、PA27 —— 21 个
- GPIOB：PB2、PB3、PB6、PB7、PB8、PB9、PB18、PB19、PB20、PB24 —— 10 个
- 合计 31 个引脚（含晶振与调试口）
- 使用的外设：ADC1、I2C1、UART0、TIMG0、TIMG7、TIMA0、VREF、SYSCTL(HFXT)、DEBUGSS
