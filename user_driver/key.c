#include "key.h"

// 编码器脉冲计数，由 GROUP1_IRQHandler 累加、calculate_speed 清零，跨 ISR 边界必须 volatile
volatile uint32_t counter_1_A = 0;
volatile uint32_t counter_2_A = 0;

// SysConfig 里 KEY9/KEY10 被配成 PULL_DOWN + EDGE_RISE 上升沿中断，
// 而实际按键模块是低电平有效（模块自带上拉），下拉会让引脚常读 0、按下也读 0，中断永不触发。
// 这里在 SYSCFG_DL_init() 之后用驱动库改回上拉，并关掉按键中断改用 10ms 轮询。
// 关中断还顺带消除一个隐患：PB6/PB7/PB19 共享 GROUP1，而 DL_GPIO_getPendingInterrupt
// 每次只返回并清除一个中断源，电机高速转时按键会被编码器脉冲挤掉。
void key_init(void)
{
    DL_GPIO_disableInterrupt(KEY_PORT, KEY_KEY9_PIN | KEY_KEY10_PIN);
    DL_GPIO_clearInterruptStatus(KEY_PORT, KEY_KEY9_PIN | KEY_KEY10_PIN);

    DL_GPIO_initDigitalInputFeatures(KEY_KEY9_IOMUX,
        DL_GPIO_INVERSION_DISABLE, DL_GPIO_RESISTOR_PULL_UP,
        DL_GPIO_HYSTERESIS_DISABLE, DL_GPIO_WAKEUP_DISABLE);

    DL_GPIO_initDigitalInputFeatures(KEY_KEY10_IOMUX,
        DL_GPIO_INVERSION_DISABLE, DL_GPIO_RESISTOR_PULL_UP,
        DL_GPIO_HYSTERESIS_DISABLE, DL_GPIO_WAKEUP_DISABLE);

    // 赛题4 启动键：外接按键 PA25，SysConfig 未配置，这里从零初始化。同样上拉+轮询，不用中断。
    DL_GPIO_initDigitalInputFeatures(KEY_S2_IOMUX,
        DL_GPIO_INVERSION_DISABLE, DL_GPIO_RESISTOR_PULL_UP,
        DL_GPIO_HYSTERESIS_DISABLE, DL_GPIO_WAKEUP_DISABLE);
}

// 按键按下为低电平：读到 0 返回 1(按下)
// KEY9/KEY10 在 GPIOB，赛题4 启动键在 GPIOA，所以端口不能写死
uint8_t get_key_state(GPIO_Regs *port, uint32_t key)
{
    uint32_t level = DL_GPIO_readPins(port, key);
    if ((level & key) == 0) return 1;
    else return 0;
}

// 连续 KEY_DEBOUNCE_CNT 次(每次 10ms)读到按下才算一次有效按键
#define KEY_DEBOUNCE_CNT 3

static uint8_t key9_cnt  = 0;
static uint8_t key10_cnt = 0;
static uint8_t key_s2_cnt = 0;

// 按键事件标志，key_scan 置位，task_run 取走后清零
volatile uint8_t key9_pressed   = 0;
volatile uint8_t key10_pressed  = 0;
volatile uint8_t key_s2_pressed = 0;

// 消抖计数：按下时递增到阈值产出一次事件，松手清零。长按不重复触发。
static void debounce(uint8_t pressed_now, uint8_t *cnt, volatile uint8_t *flag)
{
    if (pressed_now) {
        if (*cnt < KEY_DEBOUNCE_CNT) {
            (*cnt)++;
            if (*cnt == KEY_DEBOUNCE_CNT) *flag = 1;
        }
    } else {
        *cnt = 0;
    }
}

// 每 10ms 调一次
void key_scan(void)
{
    debounce(get_key_state(KEY_PORT,    KEY_KEY9_PIN),  &key9_cnt,   &key9_pressed);
    debounce(get_key_state(KEY_PORT,    KEY_KEY10_PIN), &key10_cnt,  &key10_pressed);
    debounce(get_key_state(KEY_S2_PORT, KEY_S2_PIN),    &key_s2_cnt, &key_s2_pressed);
}

void GROUP1_IRQHandler()
{
    // 按键已改为轮询，GPIOB 上只剩 PB19 一个中断源
    switch (DL_GPIO_getPendingInterrupt(GPIOB))
    {
    case DC_MOTOR_BA_IIDX:
        counter_2_A ++;
        break;

    default:
        break;
    }

    switch (DL_GPIO_getPendingInterrupt(GPIOA))
    {
    case DC_MOTOR_AA_IIDX:
        counter_1_A ++;
        break;

    default:
        break;
    }
}
