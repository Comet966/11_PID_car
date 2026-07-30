#include "task.h"
#include "motor.h"
#include "huidu.h"
#include "key.h"

static task_state_t state = TASK_IDLE;
static uint32_t start_tick  = 0;
static uint32_t stop_tick   = 0;
static uint8_t  confirm_cnt = 0;
static uint32_t last_dist_mm = 0;
// LAUNCH 结束后要进哪个状态：TASK_RUNNING(赛题2) 或 TASK_DIST_RUN(赛题4)
static task_state_t next_after_launch = TASK_RUNNING;

task_state_t task_get_state(void) { return state; }
uint32_t task_get_last_dist_mm(void) { return last_dist_mm; }

uint8_t task_is_driving(void)
{
    return (state == TASK_LAUNCH || state == TASK_RUNNING
         || state == TASK_DIST_RUN) ? 1 : 0;
}

uint32_t task_get_elapsed_ticks(void)
{
    if (state == TASK_STOPPED) return stop_tick - start_tick;
    if (task_is_driving())     return g_tick_10ms - start_tick;
    return 0;
}

// 当前有几路灰度读到线
static uint8_t line_count(void)
{
    return huidu_value[0] + huidu_value[1] + huidu_value[2]
         + huidu_value[3] + huidu_value[4];
}

static void enter_idle(void)
{
    state = TASK_IDLE;
    confirm_cnt = 0;
    motor_brake();
}

// mode = TASK_RUNNING 走赛题2(整圈找停止线)，TASK_DIST_RUN 走赛题4(定距)
static void enter_launch(task_state_t mode)
{
    state = TASK_LAUNCH;
    next_after_launch = mode;
    start_tick = g_tick_10ms;
    confirm_cnt = 0;
    motor_reset_distance();
}

static void enter_stopped(void)
{
    state = TASK_STOPPED;
    stop_tick = g_tick_10ms;
    last_dist_mm = motor_get_distance_mm();
    confirm_cnt = 0;
    motor_brake();
}

void task_run(void)
{
    // KEY10 任意状态下急停/复位
    if (key10_pressed) {
        key10_pressed = 0;
        key9_pressed = 0;
        key_s2_pressed = 0;
        enter_idle();
        return;
    }

    switch (state)
    {
    case TASK_IDLE:
        // 持续把 PI 累加器压住，避免待机期间积分爬升
        motor_brake();
        if (key9_pressed) {
            key9_pressed = 0;
            key_s2_pressed = 0;
            enter_launch(TASK_RUNNING);      // 赛题2：整圈回 A
        } else if (key_s2_pressed) {
            key_s2_pressed = 0;
            enter_launch(TASK_DIST_RUN);     // 赛题4：定距 A->B
        }
        break;

    case TASK_LAUNCH:
        adjust_motor();
        // 赛题4 不看停止线，所以出动屏蔽只需要时间条件；
        // 赛题2 必须再加"不在线上"，否则起点压在启停线上会立刻误判到达终点：
        //   起点压线   -> "不在线上"为假，一直留在 LAUNCH 直到驶离
        //   起点在线前 -> "不在线上"立刻为真，时间条件把它按住 1.0s 驶过线区
        if ((g_tick_10ms - start_tick) >= LAUNCH_BLANK_TICKS) {
            if (next_after_launch == TASK_DIST_RUN || line_count() == 0) {
                state = next_after_launch;
                confirm_cnt = 0;
            }
        }
        break;

    case TASK_DIST_RUN:
        adjust_motor();
        if (motor_get_distance_mm() >= TARGET_DIST_MM) {
            enter_stopped();
        }
        break;

    case TASK_RUNNING:
        adjust_motor();
        // 里程未达武装距离则完全不理会停止线
        if (motor_get_distance_mm() >= ARM_DIST_MM) {
            if (line_count() >= STOP_LINE_MIN_CNT) {
                confirm_cnt++;
                if (confirm_cnt >= STOP_CONFIRM_CYCLES) {
                    enter_stopped();
                }
            } else {
                confirm_cnt = 0;
            }
        }
        break;

    case TASK_STOPPED:
        motor_brake();
        // 任一启动键都回到 IDLE 准备下一轮，避免刚停车就直接又冲出去
        if (key9_pressed || key_s2_pressed) {
            key9_pressed = 0;
            key_s2_pressed = 0;
            enter_idle();
        }
        break;

    default:
        enter_idle();
        break;
    }
}
