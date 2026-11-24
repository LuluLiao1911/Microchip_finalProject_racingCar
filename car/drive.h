/* car/drive.h  負責人：B（H5）。API 簽名屬於協定，修改要走 P2 流程。規格見手冊 H5 第 6 節 */
#ifndef CAR_DRIVE_H
#define CAR_DRIVE_H
#include <stdint.h>
#define DRIVE_DEADZONE       8    /* 控制量的絕對值在 8 以內視為 0 */
#define DRIVE_RAMP_PER_10MS  4    /* 每 10 ms 最多改變 4 個控制量單位 */
#define DRIVE_MIN_PWM        25   /* 馬達起轉所需最低 PWM 百分比，待實測 */
#define DRIVE_TRIM_L         0    /* 左輪 PWM 的微調量，單位為百分點 */
#define DRIVE_TRIM_R         0    /* 右輪 PWM 的微調量，單位為百分點 */

/* 開機時呼叫。啟用雙路 PWM，將馬達輸出初始化為零。 */
void drive_init(void);

/* throttle、steer 範圍為 -100～100，正值分別為前進與右轉。
 * 將輸入混成左右輪目標。實際輸出由 drive_task 更新。
 */
void drive_set(int8_t throttle, int8_t steer);

/* pct 為輸出上限百分比（0～100），下次更新 PWM 時套用。 */
void drive_set_cap(uint8_t pct);

/* 清除目標與斜坡狀態，立即將雙路 PWM 歸零。 */
void drive_stop(void);

/* 每一圈主迴圈呼叫。每滿 10 ms 更新一次控制量和 PWM。 */
void drive_task(void);

#endif
