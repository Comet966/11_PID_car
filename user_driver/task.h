#ifndef TASK_H
#define TASK_H

#include "ti_msp_dl_config.h"

// 启停状态机。赛题2(整圈回 A) 与赛题4(A->B 定距) 共用循迹，只是终止条件不同。
typedef enum {
    TASK_IDLE = 0,   // 等待按键，电机短刹
    TASK_LAUNCH,     // 出动屏蔽期，正常循迹但不检测停止线
    TASK_RUNNING,    // 赛题2：正常循迹，里程武装后开始检测停止线
    TASK_DIST_RUN,   // 赛题4：正常循迹，跑到 TARGET_DIST_MM 就停，不看停止线
    TASK_STOPPED     // 已停车，显示总时间与里程
} task_state_t;

// ---- 可现场调整的阈值 ----
// 出动屏蔽时长(10ms 单位)。100 = 1.0s，约 300mm 行程
#define LAUNCH_BLANK_TICKS   100
// 停止线判定：至少几位读到线
#define STOP_LINE_MIN_CNT    2
// 停止线连续确认周期数，2 = 20ms
#define STOP_CONFIRM_CYCLES  2
// 里程武装距离 mm。单圈约 6142mm，5000mm 意味着最后 1.1m 才开始检测停止线，
// 弯道再怎么误判也不会触发
#define ARM_DIST_MM          1000

// ---- 赛题4：定距行驶目标距离 mm ----
// A、B 同在上方直道两端，直道 1.5m，所以 A->B 约 1500mm。
// 注意这是从「起步瞬间」算起的里程，含 LAUNCH_BLANK_TICKS 期间跑的那段。
// 实测有过冲就把这个数字调小，不足就调大。
#define TARGET_DIST_MM       1500

// 每 10ms 由 PID 中断调用一次
void task_run(void);

// 当前是否处于行驶态(需要跑 PID)
uint8_t task_is_driving(void);

task_state_t task_get_state(void);

// 本次行驶总时长，单位 10ms
uint32_t task_get_elapsed_ticks(void);

// 最后一次行驶到终点时的里程 mm（IDLE 界面用）
uint32_t task_get_last_dist_mm(void);

#endif
